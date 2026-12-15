// ofk_registry: reads an OpenFAST registry file with the pin's parser and writes the type views
// (gen_views.cpp, notes/types-views.md). The pin's own generator is untouched and still writes
// the *_Types.f90 files.
//
//   ofk_registry <registry.txt> [-I <dir>]... [-views Mod1,Mod2,...] [-F <dir>] [-H <dir>] [-T <dir>]
//
//   -I      directory to search for include/usefrom files (as openfast_registry)
//   -views  other modules whose types have generated views; fields of any other derived type
//           (framework types) are exposed as opaque handles
//   -F      write <Mod>_Views.f90 here      -H  write <Mod>_Views.hpp here
//   -T      write the round-trip test <Mod>_ViewsTest.{f90,cpp} here
#include <iostream>
#include <regex>
#include <sstream>

#include "gen_views.hpp"

int main(int argc, char *argv[])
{
    Registry reg;
    ViewOptions opt;
    std::string input;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc)
            {
                std::cerr << "ofk_registry: " << arg << " needs a value" << std::endl;
                exit(2);
            }
            return argv[++i];
        };
        if (arg == "-I")
            reg.include_dirs.push_back(next());
        else if (arg == "-F")
            opt.fortran_dir = next();
        else if (arg == "-H")
            opt.cpp_dir = next();
        else if (arg == "-T")
            opt.test_dir = next();
        else if (arg == "-views")
        {
            std::stringstream ss(next());
            for (std::string m; std::getline(ss, m, ',');)
                if (!m.empty())
                    opt.viewed.push_back(m);
        }
        else
            input = arg;
    }
    if (input.empty())
    {
        std::cerr << "usage: ofk_registry <registry.txt> [-I <dir>]... [-views M1,M2] [-F <dir>] [-H <dir>] [-T <dir>]" << std::endl;
        return 2;
    }
    const auto slash = input.find_last_of('/');
    if (slash != std::string::npos)
        reg.include_dirs.push_back(input.substr(0, slash));
    opt.source = "deps/openfast/modules/" + std::regex_replace(input, std::regex("^.*/modules/"), "");
    reg.parse(input, 0);
    return gen_views(reg, opt);
}
