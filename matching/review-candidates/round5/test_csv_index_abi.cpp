#include "../../fileparser_sq/index_ref.hpp"
static_assert(sizeof(FileInstance) == 4);
static_assert(__builtin_offsetof(IndexRef, owner) == 0);
static_assert(__builtin_offsetof(IndexRef, index) == 4);
static_assert(__is_same(decltype(&FileInstance::retain), unsigned (__stdcall FileInstance::*)()));
static_assert(__is_same(decltype(&FileInstance::release), unsigned (__stdcall FileInstance::*)()));
static_assert(__is_same(decltype(&FileInstance::row), int (FileInstance::*)()));
static_assert(__is_same(decltype(&FileInstance::column), int (FileInstance::*)()));
static_assert(__is_same(decltype(&FileInstance::cell), const char* (FileInstance::*)(int,int)));
static_assert(__is_same(decltype(&FileInstance::codepage), int (FileInstance::*)()));
static_assert(__is_same(decltype(IndexRef::owner), FileInstance*));
static_assert(__is_same(decltype(IndexRef::index), int));
