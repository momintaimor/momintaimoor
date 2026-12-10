#include "sql.hpp"
#include <cctype>
#include <ostream>
#include <stdexcept>
#include <string>

namespace minidb {
namespace {
class Parser {
    std::string_view src; std::size_t at=0;
    void ws(){while(at<src.size()&&std::isspace(static_cast<unsigned char>(src[at])))++at;}
    static bool alpha(char c){return std::isalnum(static_cast<unsigned char>(c))||c=='_';}
public:
    explicit Parser(std::string_view source):src(source){}
    bool word(std::string_view w) {
        ws(); if(at+w.size()>src.size() || (at+w.size()<src.size()&&alpha(src[at+w.size()])))return false;
        for(std::size_t n=0;n<w.size();++n) if(std::toupper(static_cast<unsigned char>(src[at+n]))!=w[n])return false;
        at+=w.size();return true;
    }
    void need(std::string_view w) {if(!word(w)) throw std::invalid_argument("expected "+std::string(w));}
    bool take(char ch){ws(); if(at==src.size()||src[at]!=ch)return false; ++at;return true;}
    void need(char ch){if(!take(ch))throw std::invalid_argument(std::string("expected ")+ch);}
    std::string literal() {
        need('\''); std::string out;
        while(at<src.size()) {
            char c=src[at++];
            if(c=='\'') {
                if(at<src.size()&&src[at]=='\''){++at;out+='\'';}
                else return out;
            } else out+=c;
        }
        throw std::invalid_argument("unclosed SQL string");
    }
    void end(){take(';');ws();if(at!=src.size())throw std::invalid_argument("unexpected trailing SQL; use one statement");}
};
std::string output_string(const std::string& value) {
    std::string out="'";
    for(char c:value) {out+=c;if(c=='\'')out+=c;}
    out+='\'';return out;
}
}
void sql(Store& db,std::string_view command,std::ostream& out) {
    Parser p(command);
    if(p.word("INSERT")) {
        p.need("INTO"); p.need("KV"); p.need("VALUES"); p.need('('); auto key=p.literal(); p.need(',');
        auto val=p.literal(); p.need(')');p.end();
        if(db.get(key))throw std::runtime_error("key already exists; use UPDATE");
        db.put(key,val);out<<"1 row inserted\n";
    } else if(p.word("UPDATE")) {
        p.need("KV");p.need("SET");p.need("VALUE");p.need('=');auto val=p.literal();
        p.need("WHERE");p.need("KEY");p.need('=');auto key=p.literal();p.end();
        if(!db.get(key)){out<<"0 rows updated\n";return;}
        db.put(key,val);out<<"1 row updated\n";
    } else if(p.word("SELECT")) {
        auto full=p.take('*'); if(!full)p.need("VALUE");p.need("FROM");p.need("KV");
        if(p.word("WHERE")) {
            p.need("KEY");p.need('=');auto key=p.literal();p.end();auto found=db.get(key);
            if(found){if(full)out<<output_string(key)<<'\t';out<<output_string(*found)<<'\n';}
            else out<<"0 rows\n";
        } else {
            p.end();
            for(const auto& key:db.keys()){ if(full)out<<output_string(key)<<'\t';out<<output_string(*db.get(key))<<'\n';}
        }
    } else if(p.word("DELETE")) {
        p.need("FROM");p.need("KV");p.need("WHERE");p.need("KEY");p.need('=');auto key=p.literal();p.end();
        if(!db.get(key)){out<<"0 rows deleted\n";return;}
        db.erase(key);out<<"1 row deleted\n";
    } else throw std::invalid_argument("expected INSERT, UPDATE, SELECT or DELETE");
}
}
