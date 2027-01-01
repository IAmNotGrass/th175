#include "../../fileparser_sq/csv_instance.hpp"
static_assert(sizeof(Csv) == 4);
static_assert(__is_abstract(Csv));
static_assert(__is_same(decltype(&Csv::retain), unsigned (__stdcall Csv::*)()));
static_assert(__is_same(decltype(&Csv::release), unsigned (__stdcall Csv::*)()));
static_assert(__is_same(decltype(&Csv::count), int (Csv::*)()));
static_assert(__is_same(decltype(&Csv::get), const char* (Csv::*)(int,int)));
static_assert(__is_same(decltype(&Csv::set), void (Csv::*)(int,int,const char*)));
static_assert(__is_same(decltype(&Csv::insertRow), void (Csv::*)(int)));
static_assert(__is_same(decltype(&Csv::deleteRow), void (Csv::*)(int)));
static_assert(__is_same(decltype(&Csv::swapRow), void (Csv::*)(int,int)));
static_assert(__is_same(decltype(&Csv::insertColumn), void (Csv::*)(int)));
static_assert(__is_same(decltype(&Csv::deleteColumn), void (Csv::*)(int)));
static_assert(__is_same(decltype(&Csv::insertCell), void (Csv::*)(int,int)));
static_assert(__is_same(decltype(&Csv::deleteCell), void (Csv::*)(int,int)));
