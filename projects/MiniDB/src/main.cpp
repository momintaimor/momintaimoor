#include "minidb.hpp"
#include "sql.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using minidb::Store;
using minidb::Stats;
using Clock = std::chrono::steady_clock;
namespace {
struct Scratch {
    fs::path dir;
    Scratch() {
        auto rng=std::random_device{}();
        for(unsigned attempt=0;attempt<10;++attempt) {
            dir=fs::temp_directory_path()/("minidb-"+std::to_string(Clock::now().time_since_epoch().count())+"-"+std::to_string(rng+attempt));
            if(fs::create_directory(dir)) return;
        }
        throw std::runtime_error("failed to create demo scratch directory");
    }
    ~Scratch(){std::error_code ec;fs::remove_all(dir,ec);}
};
std::string quote(const std::string& text) {
    std::string result="\"";
    for (unsigned char b:text) {
        if (b=='"' || b=='\\') {result+='\\';result+=static_cast<char>(b);}
        else if(b<32) {
            const char* hex="0123456789abcdef";
            result+="\\u00";result+=hex[b>>4];result+=hex[b&15];
        } else result+=static_cast<char>(b);
    }
    return result+'"';
}
void print_stats(const Stats& s) {
    std::cout << "{\"keys\":"<<s.keys<<",\"records\":"<<s.records<<",\"valid_bytes\":"<<s.valid_bytes
              <<",\"recovered_bytes\":"<<s.recovered_bytes<<'}';
}
void append_prefix(const fs::path& source,const fs::path& target,std::size_t length) {
    std::ifstream in(source,std::ios::binary);
    std::ofstream out(target,std::ios::binary|std::ios::app);
    std::string bytes(length,'\0');
    if(!in.read(bytes.data(),static_cast<std::streamsize>(length)) || !out.write(bytes.data(),static_cast<std::streamsize>(length)))
        throw std::runtime_error("could not create the synthetic incomplete-tail fixture");
}
void demo() {
    Scratch scratch;
    const auto path=scratch.dir/"demo.mdb", other=scratch.dir/"unfinished.mdb";
    Stats before,after;
    struct Trace{std::string op,key,value;std::uint64_t offset,bytes;};
    std::vector<Trace> trace;
    {
        Store db(path);
        auto put=[&](const std::string& key,const std::string& value){
            auto offset=db.stats().valid_bytes; db.put(key,value);
            trace.push_back({"PUT",key,value,offset,db.stats().valid_bytes-offset});
        };
        put("atlas","saved");put("boreal","applied");put("atlas","interview");put("cirrus","assessment");
        auto offset=db.stats().valid_bytes;
        db.erase("boreal");
        trace.push_back({"DELETE","boreal","",offset,db.stats().valid_bytes-offset});
        before=db.stats();
    }
    {Store unfinished(other);unfinished.put("delta","planned");}
    append_prefix(other,path,16);
    std::cout<<"{\"trace\":[";
    for(std::size_t i=0;i<trace.size();++i) {
        const auto& t=trace[i];
        if(i)std::cout<<',';
        std::cout<<"{\"op\":"<<quote(t.op)<<",\"key\":"<<quote(t.key)<<",\"value\":"<<quote(t.value)
                 <<",\"offset\":"<<t.offset<<",\"bytes\":"<<t.bytes<<'}';
    }
    std::cout<<"],\"before\":";print_stats(before);
    std::cout<<",\"lookup\":{";
    {
        Store recovered(path);
        after=recovered.stats();
        const auto names=std::vector<std::string>{"atlas","boreal","cirrus","delta"};
        for(std::size_t i=0;i<names.size();++i) {
            auto value=recovered.get(names[i]);
            if(value!=recovered.scan(names[i]))throw std::runtime_error("demo scan/index disagree");
            if(i)std::cout<<',';
            std::cout<<quote(names[i])<<':'<<(value?quote(*value):"null");
        }
        std::cout<<"},\"after\":";print_stats(after);
    }
    {Store reopened(path); if(reopened.stats().recovered_bytes!=0 || reopened.stats().valid_bytes!=before.valid_bytes)
        throw std::runtime_error("demo restart failed");}
    std::cout<<",\"second_restart_clean\":true}\n";
}
struct Sample { double ms; std::uint64_t sum; };
template<class Lookup> Sample time_queries(Lookup lookup,const std::vector<std::string>& queries) {
    auto t=Clock::now();
    std::uint64_t sum=0;
    for(const auto& k:queries) {
        auto v=lookup(k);
        if(v)for(unsigned char b:*v) sum=(sum*33)^b;
    }
    return {std::chrono::duration<double,std::milli>(Clock::now()-t).count(),sum};
}
void bench(unsigned rows) {
    constexpr unsigned query_count=128;
    Scratch scratch;
    auto file=scratch.dir/"bench.mdb";
    {
        // Fixture only: timed section is read-only; avoids timing 10k disk flushes during setup.
        Store setup(file,minidb::Sync::FixtureOnly);
        for(unsigned n=0;n<rows;++n)setup.put("key-"+std::to_string(n),"value-"+std::to_string(n));
    }
    Store db(file);
    auto get=[&](const auto& key){return db.get(key);};
    auto scan=[&](const auto& key){return db.scan(key);};
    std::mt19937 rng(2027);
    std::vector<std::string> queries;
    for(unsigned i=0;i<query_count;++i)queries.push_back("key-"+std::to_string(rng()%rows));
    const auto check=time_queries(get,queries).sum;
    if(time_queries(scan,queries).sum!=check)throw std::runtime_error("benchmark results do not match");
    std::vector<double> direct,seq;
    auto run=[&](auto lookup,auto& output) {
        auto r=time_queries(lookup,queries);
        if(r.sum!=check)throw std::runtime_error("benchmark results do not match");
        output.push_back(r.ms);
    };
    for(unsigned i=0;i<5;++i) {
        if(i%2) {run(scan,seq);run(get,direct);}
        else {run(get,direct);run(scan,seq);}
    }
    std::sort(direct.begin(),direct.end());std::sort(seq.begin(),seq.end());
    std::cout<<std::fixed<<std::setprecision(6)<<"{\"engine\":\"C++17 native\",\"rows\":"<<rows<<",\"lookups\":"<<query_count
             <<",\"runs\":5,\"indexed_ms\":"<<direct[2]<<",\"scan_ms\":"<<seq[2]<<",\"file_bytes\":"<<db.stats().valid_bytes
             <<",\"method\":\"Warm-cache medians; same deterministic successful lookups; alternating order; database open, index rebuild and writes excluded.\"}\n";
}
void usage() {
    std::cout<<"MiniDB | append-only key-value database\n\n"
             <<"  minidb demo                 Print native recovery trace as JSON\n"
             <<"  minidb bench [rows]         Compare indexed reads with full scans as JSON\n"
             <<"  minidb <file> put <key> <value>\n"
             <<"  minidb <file> get <key>     Indexed record lookup\n"
             <<"  minidb <file> scan <key>    Equivalent sequential scan\n"
             <<"  minidb <file> del <key>\n"
             <<"  minidb <file> list          Sorted live keys and values\n"
             <<"  minidb <file> stats        Inspect keys, history and recovery\n"
             <<"  minidb <file> sql <statement>    One SQL-style command (or read lines from stdin)\n";
}
}
int main(int argc,char** argv) {
    try {
        if(argc==1 || (argc==2 && std::string(argv[1])=="--help")){usage();return 0;}
        const std::string first=argv[1];
        if(first=="demo"&&argc==2){demo();return 0;}
        if(first=="bench"&&(argc==2||argc==3)){
            unsigned long n=10000;
            if(argc==3){std::size_t end=0;n=std::stoul(argv[2],&end);if(end!=std::string(argv[2]).size())throw std::invalid_argument("invalid row count");}
            if(n<1||n>100000)throw std::invalid_argument("use 1 to 100000 rows");
            bench(static_cast<unsigned>(n));return 0;
        }
        if(argc<3){usage();return 2;}
        const std::string cmd=argv[2];
        if(!((cmd=="put"&&argc==5)||((cmd=="get"||cmd=="scan"||cmd=="del")&&argc==4)||
             ((cmd=="stats"||cmd=="list")&&argc==3)||(cmd=="sql"&&(argc==3||argc==4)))){usage();return 2;}
        Store db(fs::u8path(argv[1]));
        const auto stats=db.stats();
        if(stats.recovered_bytes)std::cerr<<"Recovered "<<stats.recovered_bytes<<" incomplete tail bytes.\n";
        if(cmd=="sql"){
            if(argc==4)minidb::sql(db,argv[3],std::cout);
            else for(std::string line;std::getline(std::cin,line);){
                if(line==".exit")break;
                if(line.find_first_not_of(" \t\r")==std::string::npos)continue;
                try{minidb::sql(db,line,std::cout);}
                catch(const std::exception& ex){std::cerr<<"MiniDB SQL: "<<ex.what()<<'\n';}
            }
        }
        else if(cmd=="put")db.put(argv[3],argv[4]);
        else if(cmd=="del")db.erase(argv[3]);
        else if(cmd=="get"||cmd=="scan"){
            auto result=cmd=="get"?db.get(argv[3]):db.scan(argv[3]);
            if(!result){std::cerr<<"Key not found.\n";return 3;}
            std::cout<<*result<<'\n';
        }
        else if(cmd=="list"){for(const auto& key:db.keys())std::cout<<quote(key)<<"\t"<<quote(*db.get(key))<<'\n';}
        else if(cmd=="stats"){print_stats(stats);std::cout<<'\n';}
        return 0;
    } catch(const std::exception& ex){std::cerr<<"MiniDB: "<<ex.what()<<'\n';return 1;}
}
