// AVS SquirrelUtil's shallow table copy preserves raw weak references. The
// public iteration API dereferences them, so use the pinned VM's table iterator.
#include "sqpcheader.h"
#include "sqvm.h"
#include "sqtable.h"
SQInteger probe_copy_table(HSQUIRRELVM v){
    if(sq_gettop(v)!=3||sq_gettype(v,2)!=OT_TABLE||sq_gettype(v,3)!=OT_TABLE)return sq_throwerror(v,"_copy_table(source_table, destination_table)");
    SQObjectPtr source=stack_get(v,2),destination=stack_get(v,3);
    if(_table(source)==_table(destination))return 0;
    SQObjectPtr cursor,key,value;SQInteger next;
    while((next=_table(source)->Next(true,cursor,key,value))!=-1){_table(destination)->NewSlot(key,value);cursor=next;}
    return 0;
}
