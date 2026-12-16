#!/usr/bin/env python3
"""Independent AVS save reference codec for local compatibility tests.

Values are (32-bit SQ tag, payload); containers hold ordered (byte-key, value)
entries. This is diagnostic tooling. Do not publish supplied saves or decoded data.
"""
import argparse
from collections import Counter
from pathlib import Path
import struct

TABLE,ARRAY,STRING,INTEGER,FLOAT,BOOL=0x0a000020,0x08000040,0x08000010,0x05000002,0x05000004,0x01000008
LIMIT=16*1024*1024


def crypt(words, checksum):
    result=[]
    for offset, word in enumerate(words):
        state=checksum^(offset*4)
        if state&0x80000000:state-=1<<32
        # Independent modular expression, rather than native Schrage division.
        stream=(state*48271)%2147483647 or 2147483647
        result.append(word^stream)
    return result


def wrap(plain):
    plain+=bytes((-len(plain))%4)
    words=[v[0] for v in struct.iter_unpack('<I',plain)]
    checksum=0
    for word in words:checksum^=word
    return struct.pack('<'+'I'*(len(words)+1),checksum,*crypt(words,checksum))


def encode(value):
    def entries(container,depth):
        tag,items=container
        if tag not in (TABLE,ARRAY) or depth>64:raise ValueError('invalid container/depth')
        chunks=[]
        for key,child in items:
            if not key or b'\0' in key:raise ValueError('invalid key')
            child_tag,payload=child;chunks.extend([b'-' if tag==ARRAY else key,b'\0',struct.pack('<I',child_tag)])
            if child_tag in (TABLE,ARRAY):chunks.extend([entries(child,depth+1),b'\0'])
            elif child_tag==STRING:
                if b'\0' in payload:raise ValueError('NUL in string')
                chunks.extend([payload,b'\0'])
            elif child_tag in (INTEGER,FLOAT,BOOL):chunks.append(struct.pack('<I',payload))
            else:raise ValueError('unsupported tag')
        return b''.join(chunks)
    if value[0]!=TABLE:raise ValueError('root is not a table')
    return wrap(entries(value,0)+b'\0')


def decode(data):
    if len(data)<8 or len(data)>LIMIT+4 or len(data)%4:raise ValueError('file length')
    words=list(struct.unpack('<'+'I'*(len(data)//4),data));checksum=words.pop(0);plain=crypt(words,checksum)
    actual=0
    for word in plain:actual^=word
    if actual!=checksum:raise ValueError('checksum')
    blob=struct.pack('<'+'I'*len(plain),*plain);pos=0;nodes=0
    def text():
        nonlocal pos
        try:end=blob.index(0,pos)
        except ValueError:raise ValueError('unterminated string')
        result=blob[pos:end];pos=end+1;return result
    def integer():
        nonlocal pos
        if pos+4>len(blob):raise ValueError('truncated word')
        result=struct.unpack_from('<I',blob,pos)[0];pos+=4;return result
    def entries(tag,depth):
        nonlocal nodes
        if depth>64:raise ValueError('depth')
        items=[]
        while True:
            key=text()
            if not key:return tag,items
            nodes+=1
            if nodes>100000:raise ValueError('nodes')
            child_tag=integer()
            if child_tag in (TABLE,ARRAY):child=entries(child_tag,depth+1)
            elif child_tag==STRING:child=child_tag,text()
            elif child_tag in (INTEGER,FLOAT,BOOL):child=child_tag,integer()
            else:raise ValueError('unsupported tag')
            items.append((key,child))
    result=entries(TABLE,0)
    if len(blob)-pos>3 or any(blob[pos:]):raise ValueError('padding/trailing data')
    return result


def canonical(value):
    tag,payload=value
    if tag==TABLE:
        # Native newslot/rawset overwrites earlier duplicate keys.
        return tag,tuple(sorted({key:canonical(child) for key,child in payload}.items()))
    if tag==ARRAY:return tag,tuple(canonical(child) for _,child in payload)
    if tag==BOOL:return tag,int(payload!=0)
    return tag,payload


def counts(value):
    result=Counter({value[0]:1})
    if value[0] in (TABLE,ARRAY):
        for _,child in value[1]:result.update(counts(child))
    return result


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('file',type=Path)
    args=parser.parse_args();data=args.file.read_bytes();value=decode(data)
    print(dict(bytes=len(data),root_fields=len(value[1]),tags={f'{k:08x}':v for k,v in counts(value).items()}))
