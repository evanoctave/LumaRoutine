#include "greeting.hpp"

namespace greeting {

std::string greet(std::string_view name) {
    std::string text = "Hello, ";
    text += name.empty() ? std::string_view{"world"} : name;
    text += '!';
    return text;
}

} // namespace greeting
