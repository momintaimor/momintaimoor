#pragma once
#include "minidb.hpp"
#include <iosfwd>
#include <string_view>
namespace minidb { void sql(Store&, std::string_view, std::ostream&); }
