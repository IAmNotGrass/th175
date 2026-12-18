// AVS Squirrel table save format; no proprietary payload is embedded here.
#ifndef TH175_PROBE_SAVE_HPP
#define TH175_PROBE_SAVE_HPP
#include <squirrel.h>
#include <cstdint>
#include <cstring>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace probe_save {
const size_t max_bytes=16*1024*1024,max_nodes=100000,max_depth=64;
struct Value {
    uint32_t tag=OT_TABLE,bits=0;
    std::string text;
    std::vector<std::string> keys;
    std::vector<Value> children;
};
inline bool container(uint32_t tag){return tag==OT_TABLE || tag==OT_ARRAY;}
inline void check(bool valid,const char *message){if(!valid)throw std::runtime_error(message);}
inline uint32_t load32(const unsigned char *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline void store32(unsigned char *p,uint32_t value){for(int k=0;k<4;++k)p[k]=(unsigned char)(value>>(8*k));}
// One Schrage/Park-Miller step, seeded by checksum XOR byte offset (not word index).
inline uint32_t key(uint32_t checksum,uint32_t offset){
    uint32_t raw=checksum^offset;int64_t state=raw<0x80000000u?raw:int64_t(raw)-0x100000000LL;
    int64_t quotient=state/44488;
    int64_t result=(state-quotient*44488)*48271-quotient*3399;
    if(result<=0)result+=2147483647;
    return (uint32_t)result;
}
struct Stack {
    HSQUIRRELVM vm;SQInteger top;
    explicit Stack(HSQUIRRELVM v):vm(v),top(sq_gettop(v)){}
    ~Stack(){sq_settop(vm,top);}
};
struct Budget {
    size_t nodes=0,bytes=0;std::set<SQRefCounted*> active;
    void node(size_t depth){check(depth<=max_depth,"save nesting limit");check(++nodes<=max_nodes,"save node limit");}
    void string(size_t length){check(length<=max_bytes && bytes<=max_bytes-length,"save string budget");bytes+=length;}
};
inline std::string string(HSQUIRRELVM vm,SQInteger index,Budget &budget){
    const SQChar *text=nullptr;check(SQ_SUCCEEDED(sq_getstring(vm,index,&text)),"save table keys must be strings");
    SQInteger size=sq_getsize(vm,index);check(size>=0,"invalid save string");budget.string((size_t)size);
    // Native dump uses C strings and truncates embedded NUL bytes.
    return std::string(text);
}
inline Value capture(HSQUIRRELVM vm,SQInteger index,Budget &budget,size_t depth=0){
    budget.node(depth);Stack stack(vm);if(index<0)index=stack.top+index+1;
    HSQOBJECT object;check(SQ_SUCCEEDED(sq_getstackobj(vm,index,&object)),"cannot inspect save object");
    Value value;value.tag=object._type;
    switch(value.tag){
        case OT_INTEGER:case OT_BOOL:value.bits=(uint32_t)object._unVal.nInteger;return value;
        case OT_FLOAT:std::memcpy(&value.bits,&object._unVal.fFloat,4);return value;
        case OT_STRING:value.text=string(vm,index,budget);return value;
        case OT_TABLE:case OT_ARRAY:break;
        default:throw std::runtime_error("unsupported save value type (including null)");
    }
    check(budget.active.insert(object._unVal.pRefCounted).second,"cyclic save table/array");
    sq_pushnull(vm);
    while(SQ_SUCCEEDED(sq_next(vm,index))){
        std::string name=value.tag==OT_ARRAY?"-":string(vm,-2,budget);
        check(!name.empty(),"empty save table key is a terminator");value.keys.push_back(name);
        value.children.push_back(capture(vm,-1,budget,depth+1));sq_pop(vm,2);
    }
    budget.active.erase(object._unVal.pRefCounted);return value;
}
class Writer {
    std::vector<unsigned char> bytes_;
    void append(const unsigned char *data,size_t size){check(size<=max_bytes && bytes_.size()<=max_bytes-size,"save byte limit");bytes_.insert(bytes_.end(),data,data+size);}
    void byte(unsigned char value){append(&value,1);}
    void integer(uint32_t value){unsigned char word[4];store32(word,value);append(word,4);}
    void text(const std::string &value){check(value.find('\0')==std::string::npos,"embedded NUL in codec value");append((const unsigned char*)value.data(),value.size());byte(0);}
    void entries(const Value &value,size_t depth,size_t &nodes){
        check(depth<=max_depth,"save nesting limit");check(value.keys.size()==value.children.size(),"invalid codec container");
        for(size_t i=0;i<value.children.size();++i){
            check(++nodes<=max_nodes,"save node limit");const Value &child=value.children[i];
            check(!value.keys[i].empty(),"empty save table key");text(value.tag==OT_ARRAY?"-":value.keys[i]);integer(child.tag);
            if(container(child.tag)){entries(child,depth+1,nodes);byte(0);}
            else if(child.tag==OT_INTEGER || child.tag==OT_BOOL || child.tag==OT_FLOAT)integer(child.bits);
            else if(child.tag==OT_STRING)text(child.text);
            else throw std::runtime_error("unsupported save tag");
        }
    }
public:
    std::vector<unsigned char> encode(const Value &root){
        bytes_.clear();check(root.tag==OT_TABLE,"save root must be a table");size_t nodes=1;entries(root,0,nodes);byte(0);
        while(bytes_.size()%4)byte(0);
        uint32_t checksum=0;for(size_t i=0;i<bytes_.size();i+=4)checksum^=load32(bytes_.data()+i);
        std::vector<unsigned char> file(bytes_.size()+4);store32(file.data(),checksum);
        for(size_t i=0;i<bytes_.size();i+=4)store32(file.data()+4+i,load32(bytes_.data()+i)^key(checksum,i));
        return file;
    }
};
class Reader {
    std::vector<unsigned char> bytes_;size_t position_=0,nodes_=1;
    uint32_t integer(){check(position_+4<=bytes_.size(),"truncated save number/tag");uint32_t value=load32(bytes_.data()+position_);position_+=4;return value;}
    std::string text(){size_t start=position_;while(position_<bytes_.size() && bytes_[position_])++position_;check(position_<bytes_.size(),"unterminated save string");std::string value((const char*)bytes_.data()+start,position_-start);++position_;return value;}
    Value entries(uint32_t tag,size_t depth){
        check(depth<=max_depth,"save nesting limit");Value value;value.tag=tag;
        for(;;){
            std::string name=text();if(name.empty())return value;
            check(++nodes_<=max_nodes,"save node limit");Value child;child.tag=integer();
            if(container(child.tag))child=entries(child.tag,depth+1);
            else if(child.tag==OT_INTEGER || child.tag==OT_FLOAT || child.tag==OT_BOOL)child.bits=integer();
            else if(child.tag==OT_STRING)child.text=text();
            else throw std::runtime_error("unsupported save tag");
            value.keys.push_back(name);value.children.push_back(std::move(child));
        }
    }
public:
    Value decode(const std::vector<unsigned char> &file){
        position_=0;nodes_=1;check(file.size()>=8 && file.size()<=max_bytes+4 && file.size()%4==0,"invalid save file length");
        uint32_t checksum=load32(file.data()),actual=0;bytes_.resize(file.size()-4);
        for(size_t i=0;i<bytes_.size();i+=4){uint32_t word=load32(file.data()+4+i)^key(checksum,i);actual^=word;store32(bytes_.data()+i,word);}
        check(actual==checksum,"save checksum mismatch");Value root=entries(OT_TABLE,0);
        check(bytes_.size()-position_<=3,"extra data after save root");
        while(position_<bytes_.size())check(bytes_[position_++]==0,"nonzero save padding");
        return root;
    }
};
inline void push(HSQUIRRELVM vm,const Value &value){
    if(value.tag==OT_INTEGER){int32_t integer;std::memcpy(&integer,&value.bits,4);sq_pushinteger(vm,integer);}
    else if(value.tag==OT_FLOAT){SQFloat number;std::memcpy(&number,&value.bits,4);sq_pushfloat(vm,number);}
    else if(value.tag==OT_BOOL)sq_pushbool(vm,value.bits!=0);
    else if(value.tag==OT_STRING)sq_pushstring(vm,value.text.data(),value.text.size());
    else {
        if(value.tag==OT_TABLE)sq_newtable(vm);else sq_newarray(vm,0);
        SQInteger index=sq_gettop(vm);
        for(size_t i=0;i<value.children.size();++i){
            if(value.tag==OT_TABLE)sq_pushstring(vm,value.keys[i].data(),value.keys[i].size());
            push(vm,value.children[i]);
            // lang_squirrel's _restore creates table slots with newslot.
            SQRESULT result=value.tag==OT_TABLE?sq_newslot(vm,index,SQFalse):sq_arrayappend(vm,index);
            check(SQ_SUCCEEDED(result),"cannot populate restored container");
        }
    }
}
}
#endif
