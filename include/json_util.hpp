#pragma once

#include <string>
#include <vector>

namespace routeopt {

std::string json_escape(const std::string& value);
std::string json_number(double value);
std::string json_int_array(const std::vector<int>& values);

}  // namespace routeopt
