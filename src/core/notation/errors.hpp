#include <stdexcept>

namespace core::notation {

struct parse_error : std::runtime_error {
    explicit parse_error(const std::string& msg) : std::runtime_error(msg) {}
};
struct invalid_token : parse_error {
    explicit invalid_token(const std::string& msg) : parse_error(msg) {}
};
struct malformed_data : parse_error {
    explicit malformed_data(const std::string& msg) : parse_error(msg) {}
};

}
