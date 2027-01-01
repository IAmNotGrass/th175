#pragma once
#ifdef NDEBUG
#error "Table contract tests require assertions"
#endif
#include <cassert>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace memory_table_contract {
enum class Operation { cell, rows, columns, codepage };
struct Event {
    Operation op;
    int x, y;
    bool operator==(const Event &other) const {
        return op == other.op && x == other.x && y == other.y;
    }
};
using Data = std::vector<std::vector<std::string>>;
struct Probe {
    Data data;
    int encoding;
    std::vector<Event> trace;
    const std::string &cell(int column, int row) {
        assert(row >= 0 && static_cast<std::size_t>(row) < data.size());
        assert(column >= 0 && static_cast<std::size_t>(column) < data[row].size());
        trace.push_back({Operation::cell, column, row});
        return data[row][column];
    }
    int row_count() { trace.push_back({Operation::rows,0,0}); return static_cast<int>(data.size()); }
    int column_count() { trace.push_back({Operation::columns,0,0}); return static_cast<int>(data.front().size()); }
    int codepage() { trace.push_back({Operation::codepage,0,0}); return encoding; }
};
struct Output { int count; std::vector<std::string> strings; std::vector<int> integers; };
struct Adapter {
    virtual Output direct(Probe &, int column, int row) = 0;
    virtual Output indexed(Probe &, int row, int column) = 0;
    virtual Output metadata(Probe &, Operation) = 0;
    virtual ~Adapter() = default;
};
inline void expect_trace(const Probe &p, std::size_t before, std::initializer_list<Event> expected) {
    assert(p.trace.size() == before + expected.size());
    std::size_t i = before;
    for (const auto &event : expected) assert(p.trace[i++] == event);
}
inline void check_read(Adapter &subject, Probe &p, Probe &other,
                       int x, int y, const std::string &wanted, bool indexed) {
    const auto before = p.trace.size(), unrelated = other.trace.size();
    const auto output = indexed ? subject.indexed(p,y,x) : subject.direct(p,x,y);
    assert(output.count == 1 && output.integers.empty());
    assert(output.strings == std::vector<std::string>{wanted});
    assert(other.trace.size() == unrelated);
    if (indexed) expect_trace(p,before,{{Operation::columns,0,0},{Operation::cell,x,y}});
    else expect_trace(p,before,{{Operation::cell,x,y}});
}
inline void check_meta(Adapter &subject, Probe &p, Probe &other, Operation operation, int wanted) {
    const auto before = p.trace.size(), unrelated = other.trace.size();
    const auto output = subject.metadata(p,operation);
    assert(output.count == 1 && output.strings.empty());
    assert(output.integers == std::vector<int>{wanted});
    assert(other.trace.size() == unrelated);
    expect_trace(p,before,{{operation,0,0}});
}
inline void run(Adapter &subject) {
    Probe a{{{"r0c0","r0,c1","  edge  "},{"r1c0","",u8"青"}},65001,{}};
    Probe b{{{"X0","X1"},{"Y0","Y1"},{"Z0","Z1"}},1252,{}};
    const auto originalA = a.data, originalB = b.data;
    check_meta(subject,a,b,Operation::rows,2);
    check_meta(subject,b,a,Operation::rows,3);
    check_meta(subject,a,b,Operation::columns,3);
    check_meta(subject,b,a,Operation::columns,2);
    check_meta(subject,a,b,Operation::codepage,65001);
    check_meta(subject,b,a,Operation::codepage,1252);
    for (int y=0;y<3;++y) {
        for (int x=0;x<3;++x) {
            if (y<2) {
                check_read(subject,a,b,x,y,originalA[y][x],false);
                check_read(subject,a,b,x,y,originalA[y][x],true);
            }
            if (x<2) {
                check_read(subject,b,a,x,y,originalB[y][x],true);
                check_read(subject,b,a,x,y,originalB[y][x],false);
            }
        }
    }
    assert(a.data == originalA && b.data == originalB);
    assert(a.encoding == 65001 && b.encoding == 1252);
    assert(a.trace.size() == 21 && b.trace.size() == 21);
}
}
