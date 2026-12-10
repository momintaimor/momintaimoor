#include "minidb.hpp"
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string_view>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace minidb {
namespace {
constexpr std::array<unsigned char, 4> magic{'M','D','B','1'};
constexpr std::size_t header_size = 16, max_key = 1024, max_value = 1024*1024;
[[noreturn]] void io_error(const char* stage) {
    throw std::runtime_error(std::string(stage) + ": " + std::strerror(errno));
}
std::uint32_t read32(const unsigned char* p) {
    return std::uint32_t{p[0]} | (std::uint32_t{p[1]} << 8) | (std::uint32_t{p[2]} << 16) | (std::uint32_t{p[3]} << 24);
}
void write32(std::string& dst,std::uint32_t n) {
    for (unsigned i=0;i<4;++i) dst.push_back(static_cast<char>((n >> (i*8)) & 255));
}
std::uint32_t checksum(std::string_view bytes) {
    std::uint32_t n=2166136261u;
    for (unsigned char b:bytes) { n ^= b; n *= 16777619u; }
    return n;
}
void seek(std::FILE* f,std::uint64_t n) {
    if (n > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) throw std::runtime_error("file too large");
#ifdef _WIN32
    if (_fseeki64(f,static_cast<std::int64_t>(n),SEEK_SET)!=0) io_error("seek");
#else
    if (fseeko(f,static_cast<off_t>(n),SEEK_SET)!=0) io_error("seek");
#endif
}
void read_exact(std::FILE* f,void* p,std::size_t len) {
    if (std::fread(p,1,len,f)!=len) throw std::runtime_error("unexpected I/O error while reading a record");
}
void lock_exclusive(std::FILE* f) {
#ifdef _WIN32
    OVERLAPPED ov{};
    auto h=reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(f)));
    if (!LockFileEx(h,LOCKFILE_EXCLUSIVE_LOCK|LOCKFILE_FAIL_IMMEDIATELY,0,MAXDWORD,MAXDWORD,&ov))
        throw std::runtime_error("cannot acquire database lock");
#else
    if (flock(fileno(f),LOCK_EX|LOCK_NB)<0) io_error("cannot acquire database lock");
#endif
}
std::uint64_t size(std::FILE* f) {
#ifdef _WIN32
    if (_fseeki64(f,0,SEEK_END)!=0) io_error("seek");
    auto n=_ftelli64(f);
#else
    if (fseeko(f,0,SEEK_END)!=0) io_error("seek");
    auto n=ftello(f);
#endif
    if (n<0) io_error("file size");
    return static_cast<std::uint64_t>(n);
}
void trim(std::FILE* f,std::uint64_t n) {
    if (std::fflush(f)!=0) io_error("flush before truncation");
#ifdef _WIN32
    if (_chsize_s(_fileno(f),n)!=0) io_error("truncate file");
#else
    if (ftruncate(fileno(f),static_cast<off_t>(n))!=0) io_error("truncate file");
#endif
    seek(f,n);
}
}

Store::Store(const std::filesystem::path& path,Sync mode):mode_(mode) {
#ifdef _WIN32
    const int fd=_wopen(path.c_str(),_O_RDWR|_O_BINARY|_O_CREAT|_O_NOINHERIT,_S_IREAD|_S_IWRITE);
#else
    const int fd=::open(path.c_str(),O_RDWR|O_CREAT|O_CLOEXEC,0600);
#endif
    if (fd<0) io_error("open database");
#ifdef _WIN32
    file_=_fdopen(fd,"r+b");
#else
    file_=fdopen(fd,"r+b");
#endif
    if (!file_) {
#ifdef _WIN32
        _close(fd);
#else
        ::close(fd);
#endif
        io_error("open database stream");
    }
    try { lock_exclusive(file_); recover(); }
    catch (...) { std::fclose(file_); file_=nullptr; throw; }
}
Store::~Store() { if(file_) std::fclose(file_); }

void Store::require_healthy() const {
    if(!healthy_) throw std::runtime_error("write outcome uncertain; close and reopen the database before continuing");
}
void Store::sync() {
    if (std::fflush(file_)!=0) io_error("flush file");
    if(mode_==Sync::Durable) {
#ifdef _WIN32
        if (_commit(_fileno(file_))!=0) io_error("commit file");
#else
        if (fsync(fileno(file_))!=0) io_error("sync file");
#endif
    }
}

std::optional<Store::Entry> Store::read(std::uint64_t at,std::uint64_t end,bool positioned) {
    if (at > end || end-at<header_size) return std::nullopt;
    if (!positioned) seek(file_,at);
    std::array<unsigned char,header_size> h{};
    read_exact(file_,h.data(),h.size());
    if (!std::equal(magic.begin(),magic.end(),h.begin()))
        throw std::runtime_error("invalid record marker at byte "+std::to_string(at));
    if (checksum(std::string_view(reinterpret_cast<const char*>(h.data()),12))!=read32(h.data()+12))
        throw std::runtime_error("record header checksum mismatch at byte "+std::to_string(at));
    auto n=read32(h.data()+4);
    if (n<6 || n>5+max_key+max_value) throw std::runtime_error("invalid record length at byte "+std::to_string(at));
    if (end-at-header_size<n) return std::nullopt;
    std::string bytes(n,'\0');
    read_exact(file_,bytes.data(),bytes.size());
    if(checksum(bytes)!=read32(h.data()+8)) throw std::runtime_error("record checksum mismatch at byte "+std::to_string(at));
    const auto k=read32(reinterpret_cast<const unsigned char*>(bytes.data()+1));
    auto op=bytes.front();
    if (k==0 || k>max_key || k>n-5 || n-5-k>max_value || (op!='P' && op!='D') || (op=='D' && k!=n-5))
        throw std::runtime_error("invalid record body at byte "+std::to_string(at));
    return Entry{op,bytes.substr(5,k),bytes.substr(5+k),at+header_size+n};
}

void Store::recover() {
    const auto end=size(file_);
    std::uint64_t pos=0;
    seek(file_,0);
    while (pos<end) {
        auto e=read(pos,end,true);
        if (!e) { trim(file_,pos); sync(); stats_.recovered_bytes=end-pos; break; }
        if (e->op=='P') index_[e->key]=pos;
        else index_.erase(e->key);
        ++stats_.records;
        pos=e->next;
    }
    stats_.valid_bytes=pos;
}
void Store::append(char op,const std::string& key,const std::string& value) {
    require_healthy();
    if (key.empty() || key.size()>max_key || value.size()>max_value)
        throw std::invalid_argument("key must be 1–1024 bytes; value at most 1 MiB");
    std::string body(1,op);
    write32(body,static_cast<std::uint32_t>(key.size()));
    body+=key; body+=value;
    std::string record(magic.begin(),magic.end());
    write32(record,static_cast<std::uint32_t>(body.size()));
    write32(record,checksum(body));
    write32(record,checksum(record));
    record+=body;
    try {
        seek(file_,stats_.valid_bytes);
        if (std::fwrite(record.data(),1,record.size(),file_)!=record.size()) io_error("append record");
        sync();
        if (op=='P') index_[key]=stats_.valid_bytes;
        else index_.erase(key);
        stats_.valid_bytes+=record.size();
        ++stats_.records;
    } catch (...) { healthy_=false; throw; }
}
void Store::put(const std::string& key,const std::string& value) { append('P',key,value); }
void Store::erase(const std::string& key) { append('D',key,""); }
std::optional<std::string> Store::get(const std::string& key) {
    require_healthy();
    const auto i=index_.find(key);
    if (i==index_.end()) return std::nullopt;
    auto e=read(i->second,stats_.valid_bytes);
    if (!e || e->key!=key || e->op!='P') throw std::runtime_error("invalid index pointer");
    return e->value;
}
std::optional<std::string> Store::scan(const std::string& key) {
    require_healthy();
    std::optional<std::string> match;
    seek(file_,0);
    for (std::uint64_t p=0;p<stats_.valid_bytes;) {
        auto e=read(p,stats_.valid_bytes,true);
        if (!e) throw std::runtime_error("invalid record during scan");
        if (e->key==key) {
            if(e->op=='P') match=std::move(e->value);
            else match.reset();
        }
        p=e->next;
    }
    return match;
}
std::vector<std::string> Store::keys() const {
    require_healthy();
    std::vector<std::string> result;
    for (const auto& item:index_) result.push_back(item.first);
    std::sort(result.begin(),result.end()); return result;
}
Stats Store::stats() const { require_healthy(); auto s=stats_; s.keys=index_.size(); return s; }
}
