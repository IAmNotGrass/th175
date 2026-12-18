// Strict, straight-line CGS float subset for the three shipped startup programs.
#ifndef TH175_PROBE_CGS_HPP
#define TH175_PROBE_CGS_HPP
#include <squirrel.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace probe_cgs {
struct Instruction {
    enum Op {Load,Literal,Store,Add,Subtract,Multiply,Divide,Negate} op;
    size_t field;double number;
    Instruction(Op operation,size_t index=0,double value=0):op(operation),field(index),number(value){}
};
struct Program {std::vector<std::string> fields;std::vector<Instruction> code;std::string source;};
class Compiler {
    const std::string text_;size_t pos_=0,line_=1,depth_=0;std::string token_;
    std::map<std::string,size_t> fields_;Program program_;
    static bool letter(unsigned char c){return (c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_';}
    static bool digit(unsigned char c){return c>='0' && c<='9';}
    [[noreturn]] void error(const std::string &message) const {
        throw std::runtime_error("CGS subset compile error: "+program_.source+":"+std::to_string(line_)+": "+message);
    }
    void next() {
        for(;;) {
            while(pos_<text_.size() && (text_[pos_]==' ' || text_[pos_]=='\t' || text_[pos_]=='\r' || text_[pos_]=='\n'))
                if(text_[pos_++]=='\n')++line_;
            if(text_.compare(pos_,2,"//")==0) {while(pos_<text_.size() && text_[pos_]!='\n')++pos_;}
            else break;
        }
        if(pos_==text_.size()){token_.clear();return;}
        size_t start=pos_;unsigned char c=text_[pos_++];
        if(letter(c)) {while(pos_<text_.size() && (letter(text_[pos_]) || digit(text_[pos_])))++pos_;}
        else if(digit(c) || c=='.') {
            while(pos_<text_.size() && (digit(text_[pos_]) || text_[pos_]=='.'))++pos_;
            if(pos_<text_.size() && (text_[pos_]=='e' || text_[pos_]=='E')) {
                ++pos_;if(pos_<text_.size() && (text_[pos_]=='+' || text_[pos_]=='-'))++pos_;
                while(pos_<text_.size() && digit(text_[pos_]))++pos_;
            }
        } else if(std::string(";=+-*/()").find(c)==std::string::npos)error("unsupported token outside // comment");
        token_=text_.substr(start,pos_-start);
    }
    void expect(const char *token){if(token_!=token)error(std::string("expected '")+token+"', got '"+token_+"'");next();}
    size_t field() {
        auto found=fields_.find(token_);if(found==fields_.end())error("undeclared extern float: "+token_);
        size_t index=found->second;next();return index;
    }
    void emit(Instruction::Op op,size_t index=0,double value=0) {
        if(program_.code.size()>=16384)error("instruction limit exceeded");
        program_.code.emplace_back(op,index,value);
    }
    void atom() {
        if(++depth_>64)error("expression nesting limit exceeded");
        if(token_=="+" || token_=="-") {bool minus=token_=="-";next();atom();if(minus)emit(Instruction::Negate);}
        else if(token_=="(") {next();expression();expect(")");}
        else if(!token_.empty() && (digit(token_[0]) || token_[0]=='.')) {
            if(token_.find_first_of(".eE")==std::string::npos)error("integer literals are outside this float subset");
            char *end=nullptr;double value=std::strtod(token_.c_str(),&end);
            if(end!=token_.c_str()+token_.size() || end==token_.c_str())error("invalid float literal");
            emit(Instruction::Literal,0,value);next();
        } else emit(Instruction::Load,field());
        --depth_;
    }
    void product() {atom();while(token_=="*" || token_=="/"){bool multiply=token_=="*";next();atom();emit(multiply?Instruction::Multiply:Instruction::Divide);}}
    void expression() {product();while(token_=="+" || token_=="-"){bool add=token_=="+";next();product();emit(add?Instruction::Add:Instruction::Subtract);}}
public:
    Compiler(const std::string &text,const std::string &source):text_(text) {program_.source=source;}
    Program compile() {
        if(text_.size()>65536)error("source limit exceeded");
        // Source bytes can contain Shift-JIS in comments; tokenize bytes, not Unicode.
        if(text_.compare(0,3,"\xef\xbb\xbf")==0)pos_=3;
        next();
        while(token_=="extern") {
            next();expect("float");
            if(token_.empty() || !letter(token_[0]) || fields_.count(token_))error("invalid/duplicate extern name");
            if(program_.fields.size()>=256)error("extern limit exceeded");
            fields_[token_]=program_.fields.size();program_.fields.push_back(token_);next();expect(";");
        }
        while(!token_.empty()) {size_t index=field();expect("=");expression();expect(";");emit(Instruction::Store,index);}
        return std::move(program_);
    }
};
inline void evaluate(const Program &program,std::vector<double> &values) {
    std::vector<double> stack;stack.reserve(program.code.size());
    for(const Instruction &i:program.code) {
        switch(i.op) {
        case Instruction::Load:stack.push_back(values.at(i.field));break;
        case Instruction::Literal:stack.push_back(i.number);break;
        case Instruction::Store:values.at(i.field)=stack.back();stack.pop_back();break;
        case Instruction::Negate:stack.back()=-stack.back();break;
        default: {
            double right=stack.back();stack.pop_back();double left=stack.back();
            // Every result is materialized as binary64, as in the original VM.
            switch(i.op) {
            case Instruction::Add:stack.back()=left+right;break;
            case Instruction::Subtract:stack.back()=left-right;break;
            case Instruction::Multiply:stack.back()=left*right;break;
            case Instruction::Divide:stack.back()=left/right;break;
            default:throw std::runtime_error("invalid CGS instruction");
            }
        }
        }
    }
    if(!stack.empty())throw std::runtime_error("invalid CGS stack balance");
}
struct Resolver {HSQOBJECT object;bool active=true;Resolver(){sq_resetobject(&object);}};
} // namespace probe_cgs

class ProbeCGS {
    std::map<SQUserPointer,std::unique_ptr<probe_cgs::Program>> programs_;
    std::map<SQUserPointer,std::unique_ptr<probe_cgs::Resolver>> resolvers_;
    uintptr_t next_=1;
    SQUserPointer fresh_handle() {
        if(next_>0x7fffffff)throw std::runtime_error("CGS handle space exhausted");
        // Reserve the high half of the 32-bit handle space for CGS.
        return reinterpret_cast<SQUserPointer>(0x80000000u | next_++);
    }
    static SQUserPointer handle(HSQUIRRELVM v,SQInteger index) {
        SQUserPointer result=nullptr;
        if(sq_gettype(v,index)!=OT_NULL && SQ_FAILED(sq_getuserpointer(v,index,&result)))
            throw std::runtime_error("CGS expects an opaque program/resolver handle");
        return result;
    }
public:
    void clear(HSQUIRRELVM v) {
        for(auto &item:resolvers_)if(item.second->active){sq_release(v,&item.second->object);item.second->active=false;}
        resolvers_.clear();programs_.clear();
    }
    SQInteger compile(HSQUIRRELVM v,const std::string &text,const std::string &source) {
        std::unique_ptr<probe_cgs::Program> program(new probe_cgs::Program(probe_cgs::Compiler(text,source).compile()));
        printf("CGS compiled %s externs=%u instructions=%u subset=straight-line-float\n",source.c_str(),(unsigned)program->fields.size(),(unsigned)program->code.size());
        SQUserPointer pointer=fresh_handle();programs_[pointer]=std::move(program);sq_pushuserpointer(v,pointer);return 1;
    }
    SQInteger resolver(HSQUIRRELVM v) {
        if(sq_gettop(v)!=2)throw std::runtime_error("_cgs_create_resolver(object)");
        if(sq_gettype(v,2)==OT_NULL){sq_pushnull(v);return 1;}
        if(sq_gettype(v,2)!=OT_TABLE && sq_gettype(v,2)!=OT_INSTANCE)
            throw std::runtime_error("CGS resolver currently supports tables and class instances");
        std::unique_ptr<probe_cgs::Resolver> resolver(new probe_cgs::Resolver);
        sq_getstackobj(v,2,&resolver->object);sq_addref(v,&resolver->object);
        SQUserPointer pointer=fresh_handle();resolvers_[pointer]=std::move(resolver);sq_pushuserpointer(v,pointer);return 1;
    }
    SQInteger destroy(HSQUIRRELVM v) {
        if(sq_gettop(v)!=2)throw std::runtime_error("_cgs_destroy_resolver(resolver)");
        SQUserPointer pointer=handle(v,2);if(!pointer)return 0;
        auto found=resolvers_.find(pointer);
        if(found==resolvers_.end() || !found->second->active)throw std::runtime_error("invalid or released CGS resolver");
        sq_release(v,&found->second->object);resolvers_.erase(found);return 0;
    }
    SQInteger wake(HSQUIRRELVM v) {
        SQInteger count=sq_gettop(v);
        if(count!=2 && count!=3)throw std::runtime_error("_cgs_wakeup_vm(program [, resolver])");
        SQUserPointer pointer=handle(v,2);if(!pointer)return 0;
        auto found=programs_.find(pointer);if(found==programs_.end())throw std::runtime_error("invalid CGS program handle");
        probe_cgs::Resolver *resolver=nullptr;
        if(count==3 && (pointer=handle(v,3))!=nullptr) {
            auto r=resolvers_.find(pointer);
            if(r==resolvers_.end() || !r->second->active)throw std::runtime_error("invalid or released CGS resolver");
            resolver=r->second.get();
        }
        const probe_cgs::Program &program=*found->second;
        std::vector<double> values(program.fields.size(),0.0);std::vector<bool> exists(program.fields.size(),false);
        // Native VM snapshots every extern, computes in double, then writes all back.
        // Native SqRefValue bypasses metamethods and turns existing slots into SQFloat.
        for(size_t i=0;resolver && i<values.size();++i) {
            SQInteger top=sq_gettop(v);sq_pushobject(v,resolver->object);sq_pushstring(v,program.fields[i].c_str(),-1);
            if(SQ_SUCCEEDED(sq_rawget(v,-2))) {
                exists[i]=true;
                if(sq_gettype(v,-1)==OT_INTEGER){SQInteger value=0;sq_getinteger(v,-1,&value);values[i]=(double)value;}
                else if(sq_gettype(v,-1)==OT_FLOAT){SQFloat value=0;sq_getfloat(v,-1,&value);values[i]=(double)value;}
            }
            sq_settop(v,top);
        }
        probe_cgs::evaluate(program,values);
        for(size_t i=0;resolver && i<values.size();++i)if(exists[i]) {
            SQInteger top=sq_gettop(v);sq_pushobject(v,resolver->object);sq_pushstring(v,program.fields[i].c_str(),-1);sq_pushfloat(v,(SQFloat)values[i]);
            SQRESULT result=sq_rawset(v,-3);sq_settop(v,top);
            if(SQ_FAILED(result))throw std::runtime_error("cannot update CGS extern slot: "+program.fields[i]);
        }
        return 0;
    }
};
#endif
