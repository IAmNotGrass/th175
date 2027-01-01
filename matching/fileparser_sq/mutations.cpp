// Static source reconstruction. Interface names are inferred.
struct Csv {
    virtual void slot0() = 0;
    virtual void slot1() = 0;
    virtual void slot2() = 0;
    virtual void slot3() = 0;
    virtual void slot4() = 0;
    virtual void slot5() = 0;
    virtual void slot6() = 0;
    virtual void slot7() = 0;
    virtual void insertRow(int position) = 0; // +0x20
    virtual void deleteRow(int position) = 0;
    virtual void slot10() = 0;
    virtual void insertColumn(int position) = 0; // +0x2c
    virtual void deleteColumn(int position) = 0;
    virtual void slot13() = 0;
    virtual void insertCell(int x, int y) = 0;
    virtual void deleteCell(int x, int y) = 0;
};
struct SquirrelFunctions {
    void(__cdecl *beforeTop[29])();
    int(__cdecl *getTop)(void *);
    void(__cdecl *beforeInteger[29])();
    int(__cdecl *getInteger)(void *, int, int *);
    void(__cdecl *beforeInstance[15])();
    int(__cdecl *getInstance)(void *, int, void **, void *);
    void(__cdecl *beforeError[43])();
    int(__cdecl *throwError)(void *, const char *);
};
extern "C" SquirrelFunctions *squirrel;
extern "C" const char argumentError[];
// Keep the arity-specific validation and argument order identical across the six mutations.
#define CSV_MUTATE_ONE(callback, method) \
    extern "C" int __cdecl callback(void *vm) { \
        Csv *p_csv = nullptr; \
        squirrel->getInstance(vm, 1, reinterpret_cast<void **>(&p_csv), nullptr); \
        if (!p_csv) \
            return squirrel->throwError(vm, "invalid instance"); \
        int count = squirrel->getTop(vm) - 1; \
        if (count != 1) \
            return squirrel->throwError(vm, argumentError); \
        int position = -1; \
        squirrel->getInteger(vm, 2, &position); \
        p_csv->method(position); \
        return 0; \
    }

#define CSV_MUTATE_TWO(callback, method) \
    extern "C" int __cdecl callback(void *vm) { \
        Csv *p_csv = nullptr; \
        squirrel->getInstance(vm, 1, reinterpret_cast<void **>(&p_csv), nullptr); \
        if (!p_csv) \
            return squirrel->throwError(vm, "invalid instance"); \
        int count = squirrel->getTop(vm) - 1; \
        if (count != 2) \
            return squirrel->throwError(vm, argumentError); \
        int x = -1; \
        squirrel->getInteger(vm, 2, &x); \
        int y = -1; \
        squirrel->getInteger(vm, 3, &y); \
        p_csv->method(x, y); \
        return 0; \
    }

CSV_MUTATE_TWO(insert_cell, insertCell)
CSV_MUTATE_ONE(insert_column, insertColumn)
CSV_MUTATE_ONE(insert_row, insertRow)
CSV_MUTATE_TWO(delete_cell, deleteCell)
CSV_MUTATE_ONE(delete_column, deleteColumn)
CSV_MUTATE_ONE(delete_row, deleteRow)
#undef CSV_MUTATE_TWO
#undef CSV_MUTATE_ONE
