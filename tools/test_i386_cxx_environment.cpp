#include <iostream>
#include <string>
static_assert(sizeof(void*) == 4);
int main() {
    std::string text = "ordinary C++ link smoke";
    std::cout << text << '\n';
    return 0;
}
