#pragma once
// Shared ABI of the owner retained by an indexed CSV instance.
struct FileInstance {
    virtual int __stdcall query(const void *, void **);
    virtual unsigned __stdcall retain();
    virtual unsigned __stdcall release();
    virtual int row();
    virtual int column();
    virtual const char *cell(int, int);
    virtual void slot6();
    virtual int codepage();
};
struct IndexRef {
    FileInstance *owner;
    int index;
};
static_assert(sizeof(IndexRef) == 8, "x86 index reference");
