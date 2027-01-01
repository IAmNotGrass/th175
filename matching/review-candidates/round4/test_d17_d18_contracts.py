#!/usr/bin/env python3
"""Synthetic compile-time characterization only, D17/D18; no target binary use."""

import argparse
import hashlib
from pathlib import Path
import subprocess
import sys

PIN = "8280a7658086e7a4e73ce41e85bd17bda7affb75"
SOURCES = {
    "matching/system/core.cpp": "52de9c02ae23a91484472c2b3cfee5c1ed0bc3058f943b1d6263731a41ab0447",
    "matching/system/model.cpp": "0d124d1ad3701233777fd3e94630c94bbc0658dcbb6a4a3d374a87e9525bd95b",
    "matching/script_abi.toml": "81ec96d16f6db53fee2cdcf38ce38c2c9409af62f79184d0e1f540a8cee8f4b2",
    "matching/REVIEW_STAGE4.md": "5deacda081a7e7a4be7125221dffed7ca2de8bd411c221ef9060835de233be0f",
}
HARNESS_SHA = "4c92f1386cf25439c3f5b2089519fba2d089d5457375c9bd4b9644c5361286d2"
TEMPLATE = r'''#include <string>
#include <vector>
#include <regex>
#include <cstddef>
constexpr char initialName[]="",emptyPrefix[]="",emptyName[]="";
constexpr int iteratorClass=42,releaseIterator=7;
constexpr int findArgs=1,attributesArgs=2,rawArgs=3;
@SEARCH@
static_assert(sizeof(Search::name)==520);
static_assert(sizeof(Search::data.filename)==260);
static constexpr bool fitsIndex(std::size_t length){return length<sizeof(Search::name);}
static_assert(fitsIndex(519)&&!fitsIndex(520));
static constexpr bool filterActive(const char* filter){ @FILTER@ return true; } return false; }
static_assert(!filterActive(nullptr)&&!filterActive("")&&filterActive("*"));
struct IndexReader {
  const char *key[3]{},*val[3]{};
  int countValue=0,releases=0,entryCalls=0;
  constexpr int count(){return countValue;}
  constexpr const char *entry(int c,int i){++entryCalls;return c?val[i]:key[i];}
  constexpr void release(){++releases;}
};
struct Attr {
 constexpr int atoi(const char* p){int n=0,sign=1;if(*p=='-'){sign=-1;++p;}while(*p>='0'&&*p<='9'){n=n*10+(*p-'0');++p;}return n*sign;}
 bool service2c=true,openGood=true,rawCalled=false,openedCalled=false;
 std::string inputPrefix;
 unsigned raw=0x1234;
 IndexReader r;
 constexpr void IndexRequest(const std::string& prefix, IndexReader** reader, bool& opened){openedCalled=true;inputPrefix=prefix;opened=openGood;if(openGood)*reader=&r;}
 constexpr unsigned GetFileAttributesA(const char*){rawCalled=true;return raw;}
 @ATTR@
};
struct Sq {
 int arity=0,gets=0,errorCode=0,pushes=0,pushed=0,objects=0,instances=0,removes=0,sets=0,hooks=0;
 bool writeArg[4]{};
 const char *arg[4]{};
 int status[4]{};
 void* handleSet=nullptr;
 constexpr int getTop(void*){return arity;}
 constexpr int error(void*,int code){errorCode=code;return -7;}
 constexpr int getString(void*,int i,const char** out){++gets;if(writeArg[i])*out=arg[i];return status[i];}
 constexpr void pushObject(void*,int){++objects;}
 constexpr void createInstance(void*,int){++instances;}
 constexpr void remove(void*,int){++removes;}
 constexpr void setInstance(void*,int,void* p){++sets;handleSet=p;}
 constexpr void setReleaseHook(void*,int,int){++hooks;}
 constexpr void pushInteger(void*,int v){++pushes;pushed=v;}
};
struct Sys {
 int findCalls=0,attrCalls=0,rawCalls=0;
 const char *path=nullptr,*filter=nullptr;
 unsigned result=0x12345678;
 void* found=nullptr;
 constexpr void* findFile(const char* p,const char* f){++findCalls;path=p;filter=f;return found;}
 constexpr unsigned fileAttributes(const char* p){++attrCalls;path=p;return result;}
 constexpr unsigned rawAttributes(const char* p){++rawCalls;path=p;return result;}
};
struct Harness {
 Sq script; Sys system; Sq* g_squirrel=&script; Sys* g_system=&system;
 @CB@
};
constexpr bool callbacks(){
 { Harness h;h.script.arity=1;if(h.getFileAttributesCallback(nullptr)!=-7||h.script.errorCode!=2||h.script.gets||h.system.attrCalls)return false;}
 { Harness h;h.script.arity=2;h.script.status[2]=-1;if(h.getFileAttributesCallback(nullptr)!=1||h.system.path||h.system.attrCalls!=1||h.script.pushes!=1)return false;}
 { Harness h;h.script.arity=2;h.script.status[2]=-1;h.script.writeArg[2]=true;h.script.arg[2]="valid";if(h.getFileAttributesCallback(nullptr)!=1||!h.system.path||h.script.pushed!=0x12345678)return false;}
 { Harness h;h.script.arity=2;h.script.status[2]=-1;if(h.getFileAttributesRawCallback(nullptr)!=1||h.system.path||h.system.rawCalls!=1||h.script.pushes!=1)return false;}
 { Harness h;h.script.arity=2;if(h.findFileCallback(nullptr)!=-7||h.script.errorCode!=1||h.script.gets||h.system.findCalls)return false;}
 { Harness h;h.script.arity=3;h.script.writeArg[2]=true;h.script.arg[2]="root";h.script.status[3]=-1;if(h.findFileCallback(nullptr)!=1||!h.system.path||h.system.filter||h.script.gets!=2||h.system.findCalls!=1||h.script.objects!=1||h.script.instances!=1||h.script.removes!=1||h.script.sets!=1||h.script.hooks!=1||h.script.handleSet)return false;}
 { Harness h;h.script.arity=3;h.script.status[2]=-1;h.script.writeArg[3]=true;h.script.arg[3]="*";if(h.findFileCallback(nullptr)!=1||h.system.path||!h.system.filter||h.system.findCalls!=1)return false;}
 return true;
}
static_assert(callbacks());
constexpr bool attrs(){
 { Attr h; if(h.fileAttributes("bare")!=~0u||h.openedCalled||h.rawCalled)return false; }
 { Attr h; if(h.fileAttributes("root/")!=~0u||h.openedCalled||h.rawCalled)return false; }
 { Attr h; if(h.fileAttributes("root\\")!=~0u||h.openedCalled||h.rawCalled)return false; }
 { Attr h; h.r.countValue=1;h.r.key[0]="a";h.r.val[0]="32";if(h.fileAttributes("root/a")!=32||h.inputPrefix!="root/"||h.rawCalled||h.r.releases!=1||h.r.entryCalls!=2)return false; }
 { Attr h;h.r.countValue=1;h.r.key[0]="a";h.r.val[0]="16";if(h.fileAttributes("root\\a")!=16||h.inputPrefix!="root\\"||h.rawCalled||h.r.releases!=1)return false;}
 { Attr h;h.r.countValue=1;h.r.key[0]="mid\\a";h.r.val[0]="5";if(h.fileAttributes("root/mid\\a")!=5||h.inputPrefix!="root/"||h.rawCalled)return false;}
 { Attr h;h.r.countValue=2;h.r.key[0]="a";h.r.key[1]="a";h.r.val[0]=nullptr;h.r.val[1]="42";if(h.fileAttributes("root/a")!=0||h.r.entryCalls!=2||h.r.releases!=1)return false;}
 { Attr h;h.r.countValue=1;h.r.key[0]="a";h.r.val[0]="-1";if(h.fileAttributes("root/a")!=~0u||h.rawCalled)return false;}
 { Attr h;h.openGood=false;if(h.fileAttributes("root/a")!=h.raw||!h.openedCalled||!h.rawCalled||h.r.releases)return false;}
 { Attr h;h.r.countValue=1;h.r.key[0]=nullptr;if(h.fileAttributes("root/a")!=h.raw||!h.rawCalled||h.r.releases!=1||h.r.entryCalls!=1)return false;}
 { Attr h;h.service2c=false;if(h.fileAttributes("root/a")!=h.raw||h.openedCalled||!h.rawCalled)return false;}
 return true;
}
static_assert(attrs());
'''

def extract(text, needle):
    index = text.index(needle)
    start = text.rfind("\n", 0, index) + 1
    cursor = text.index("{", index) + 1
    depth = 1
    while depth:
        depth += (text[cursor] == "{") - (text[cursor] == "}")
        cursor += 1
    return text[start:cursor]

def require(condition, message):
    if not condition:
        raise ValueError(message)

def generate(root):
    sources = {}
    for path, expected in SOURCES.items():
        data = (root / path).read_bytes()
        require(hashlib.sha256(data).hexdigest() == expected, f"source digest mismatch: {path}")
        sources[path] = data.decode("utf-8")
    core = sources["matching/system/core.cpp"]
    model = sources["matching/system/model.cpp"]
    abi = sources["matching/script_abi.toml"]
    stage = sources["matching/REVIEW_STAGE4.md"]
    require("sq_fn_099f0" in abi and "不写输出" in abi and
            "0x9a26" in stage and "0x9a38" in stage and "0x9a36" in stage,
            "historical negative no-write evidence missing")
    callbacks = "\n".join(
        extract(model, "int __cdecl " + name + "(void *vm)")
        for name in (
            "findFileCallback", "getFileAttributesCallback", "getFileAttributesRawCallback"
        )
    ).replace("int __cdecl ", "constexpr int ")
    attributes = extract(core, "unsigned SystemAPI::fileAttributes(const char *path)").replace(
        "unsigned SystemAPI::", "constexpr unsigned "
    )
    search = extract(core, "struct Search {") + ";"
    predicate = "if (filter && *filter) {"
    require(core.count(predicate) == 1, "filter predicate not unique")
    harness = TEMPLATE
    for token, text in (("@SEARCH@", search), ("@FILTER@", predicate),
                        ("@ATTR@", attributes), ("@CB@", callbacks)):
        require(harness.count(token) == 1, "template token not unique: " + token)
        harness = harness.replace(token, text)
    data = harness.encode("utf-8")
    require(hashlib.sha256(data).hexdigest() == HARNESS_SHA, "generated harness digest mismatch")
    return data

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source_root", type=Path, help="tree containing the four exact public pinned paths")
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--emit-only", action="store_true", help="write generated C++ to standard output instead of compiling")
    args = parser.parse_args()
    data = generate(args.source_root)
    if args.emit_only:
        sys.stdout.buffer.write(data)
        return
    subprocess.run(
        [args.compiler, "-std=c++20", "-Wall", "-Wextra", "-Werror", "-x", "c++", "-fsyntax-only", "-"],
        input=data, check=True,
    )
    print(f"PASS D17/D18 synthetic compile-time checks: {HARNESS_SHA}; pin {PIN}")

if __name__ == "__main__":
    main()
