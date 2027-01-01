#include "table_contract.hpp"
#include <cstdlib>
using namespace memory_table_contract;
class SyntheticAdapter final : public Adapter {
    Output direct(Probe &table,int column,int row) override {
        return {1,{table.cell(column,row)},{}};
    }
    Output indexed(Probe &table,int row,int column) override {
        const auto columns = table.column_count();
        assert(column >= 0 && column < columns);
        return {1,{table.cell(column,row)},{}};
    }
    Output metadata(Probe &table,Operation operation) override {
        switch (operation) {
        case Operation::rows: return {1,{}, {table.row_count()}};
        case Operation::columns: return {1,{}, {table.column_count()}};
        case Operation::codepage: return {1,{}, {table.codepage()}};
        case Operation::cell: break;
        }
        std::abort();
    }
};
int main() {
    SyntheticAdapter synthetic;
    run(synthetic);
}
