#pragma once
// Exception thrown by every data-structure operation that cannot be completed
// (empty list, missing record, duplicate, invalid input, bad position).
// The GUI catches it and shows e.what() to the user.
#include <stdexcept>
#include <string>

namespace cn {

class DSError : public std::runtime_error {
public:
    explicit DSError(const std::string& message) : std::runtime_error(message) {}
};

} // namespace cn
