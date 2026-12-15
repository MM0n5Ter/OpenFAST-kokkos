// ofk_registry: the type-view back end (gen_views.cpp). The parser is the pin's.
#ifndef OFK_GEN_VIEWS_HPP
#define OFK_GEN_VIEWS_HPP

#include <string>
#include <vector>

#include "registry.hpp"  // deps/openfast/modules/openfast-registry/src

struct ViewOptions {
    std::vector<std::string> viewed;  // other modules that have generated views
    std::string fortran_dir, cpp_dir, test_dir;
    std::string source;
};

int gen_views(const Registry &reg, const ViewOptions &opt);

#endif
