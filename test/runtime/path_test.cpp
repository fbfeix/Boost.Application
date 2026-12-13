#include "check.hpp"

#include <boost/application/runtime/application.hpp>

#include <filesystem>

int main() {
    const auto path = boost::application::executable_path();
    CHECK(path.has_value());
    CHECK(path->is_absolute());
    CHECK(std::filesystem::exists(*path));
    CHECK(path->filename() == "runtime_path");
    CHECK(!boost::application::executable_path<boost::application::wasm_platform>().has_value());
    return failures == 0 ? 0 : 1;
}
