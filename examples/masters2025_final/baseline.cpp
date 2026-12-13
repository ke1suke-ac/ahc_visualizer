#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#ifdef USE_ORIGINAL
#include "lib.original.hpp"
#else
#include "lib.hpp"
#endif
int main(int argc, char** argv) {
    if (argc!=3) return 2;
    std::ifstream in(argv[1]),out(argv[2]);std::ostringstream a,b;a<<in.rdbuf();b<<out.rdbuf();
    const auto input=parse_input(a.str());const auto parsed=parse_output(input,b.str());
    if (const auto* error = std::get_if<std::string>(&parsed)) { std::cout << "PARSE " << *error; return 0; }
    const auto& output = std::get<Output>(parsed);
    const auto [score,error]=compute_score(input,output);
    std::cout<<score<<'\t'<<error<<'\n';
}
