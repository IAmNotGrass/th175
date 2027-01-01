#pragma once
// Shared CSV vtable prefix. Names below follow observed public call sites.
struct Csv {
    virtual void slot0() = 0;
    virtual unsigned __stdcall retain() = 0;
    virtual unsigned __stdcall release() = 0;
    virtual int count() = 0;
    virtual void slot4() = 0;
    virtual const char *get(int x, int y) = 0;
    virtual void set(int, int, const char *) = 0;
    virtual void slot7() = 0;
    virtual void insertRow(int position) = 0;
    virtual void deleteRow(int position) = 0;
    virtual void swapRow(int, int) = 0;
    virtual void insertColumn(int position) = 0;
    virtual void deleteColumn(int position) = 0;
    virtual void slot13() = 0;
    virtual void insertCell(int x, int y) = 0;
    virtual void deleteCell(int x, int y) = 0;
};
