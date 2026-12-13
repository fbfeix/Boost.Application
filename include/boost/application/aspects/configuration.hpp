// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_APPLICATION_CONFIGURATION_ASPECT_HPP
#define BOOST_APPLICATION_CONFIGURATION_ASPECT_HPP

#include <cctype>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace boost { namespace application {

enum class configuration_format { ini, json, xml };

// Flat key/value view of an ini, json or xml document.
// Nested objects become dot keys: server.name. The xml document element is
// kept when it is the only element, and dropped when it only wraps children.
class configuration {
public:
    static configuration parse(std::string_view text, configuration_format format) {
        configuration parsed;
        switch (format) {
        case configuration_format::ini:
            parse_ini(text, parsed.values_);
            break;
        case configuration_format::json:
            parse_json(text, parsed.values_);
            break;
        case configuration_format::xml:
            parse_xml(text, parsed.values_);
            break;
        }
        return parsed;
    }

    static configuration load(const std::filesystem::path& path, configuration_format format) {
        std::ifstream input(path);
        if (!input) {
            throw std::system_error(errno, std::generic_category(), path.string());
        }
        std::ostringstream buffer;
        buffer << input.rdbuf();
        return parse(buffer.str(), format);
    }

    std::optional<std::string> find(std::string_view key) const {
        const auto it = values_.find(std::string(key));
        if (it == values_.end()) {
            return std::nullopt;
        }
        return it->second;
    }

    std::string get(std::string_view key) const {
        const auto value = find(key);
        if (!value) {
            throw std::out_of_range(std::string(key));
        }
        return *value;
    }

private:
    static std::string trim(std::string_view text) {
        std::size_t begin = 0;
        while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
            ++begin;
        }
        std::size_t end = text.size();
        while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
            --end;
        }
        return std::string(text.substr(begin, end - begin));
    }

    static void parse_ini(std::string_view text, std::map<std::string, std::string>& values) {
        std::string section;
        std::size_t line_start = 0;
        while (line_start <= text.size()) {
            const std::size_t line_end = text.find('\n', line_start);
            std::string_view line = text.substr(
                line_start, (line_end == std::string_view::npos ? text.size() : line_end) - line_start);
            if (!line.empty() && line.back() == '\r') {
                line.remove_suffix(1);
            }
            const std::string trimmed = trim(line);
            if (trimmed.empty() || trimmed.front() == '#' || trimmed.front() == ';') {
                // comment or blank
            } else if (trimmed.front() == '[' && trimmed.back() == ']') {
                section = trim(std::string_view(trimmed).substr(1, trimmed.size() - 2));
            } else {
                const auto split = trimmed.find('=');
                if (split == std::string::npos) {
                    throw std::invalid_argument("ini entry needs '='");
                }
                const std::string key = trim(std::string_view(trimmed).substr(0, split));
                const std::string value = trim(std::string_view(trimmed).substr(split + 1));
                values[section.empty() ? key : section + "." + key] = value;
            }
            if (line_end == std::string_view::npos) {
                break;
            }
            line_start = line_end + 1;
        }
    }

    static void parse_json(std::string_view text, std::map<std::string, std::string>& values) {
        struct parser {
            std::string_view in;
            std::size_t index = 0;
            std::map<std::string, std::string>& values;

            [[noreturn]] void fail(const char* message) const { throw std::invalid_argument(message); }

            void skip() {
                while (index < in.size() && std::isspace(static_cast<unsigned char>(in[index])) != 0) {
                    ++index;
                }
            }

            char peek() {
                skip();
                if (index >= in.size()) {
                    fail("unexpected end of json");
                }
                return in[index];
            }

            char get() {
                const char character = peek();
                ++index;
                return character;
            }

            void expect(char character) {
                if (get() != character) {
                    fail("unexpected json token");
                }
            }

            std::string parse_string() {
                expect('"');
                std::string value;
                while (index < in.size()) {
                    const char character = in[index++];
                    if (character == '"') {
                        return value;
                    }
                    if (character != '\\') {
                        value.push_back(character);
                        continue;
                    }
                    if (index >= in.size()) {
                        fail("truncated json escape");
                    }
                    const char escaped = in[index++];
                    switch (escaped) {
                    case '"':
                    case '\\':
                    case '/':
                        value.push_back(escaped);
                        break;
                    case 'n':
                        value.push_back('\n');
                        break;
                    case 't':
                        value.push_back('\t');
                        break;
                    case 'r':
                        value.push_back('\r');
                        break;
                    default:
                        fail("unsupported json escape");
                    }
                }
                fail("unterminated json string");
            }

            std::string parse_atom() {
                skip();
                if (in.compare(index, 4, "true") == 0) {
                    index += 4;
                    return "true";
                }
                if (in.compare(index, 5, "false") == 0) {
                    index += 5;
                    return "false";
                }
                if (in.compare(index, 4, "null") == 0) {
                    index += 4;
                    return "null";
                }
                const std::size_t start = index;
                if (index < in.size() && in[index] == '-') {
                    ++index;
                }
                if (index >= in.size() || std::isdigit(static_cast<unsigned char>(in[index])) == 0) {
                    fail("expected json value");
                }
                while (index < in.size() &&
                       (std::isdigit(static_cast<unsigned char>(in[index])) != 0 || in[index] == '.' ||
                           in[index] == 'e' || in[index] == 'E' || in[index] == '+')) {
                    ++index;
                }
                return std::string(in.substr(start, index - start));
            }

            void parse_value(const std::string& key) {
                const char character = peek();
                if (character == '{') {
                    parse_object(key);
                } else if (character == '[') {
                    fail("json arrays are not supported");
                } else if (character == '"') {
                    values[key] = parse_string();
                } else {
                    values[key] = parse_atom();
                }
            }

            void parse_object(const std::string& prefix) {
                expect('{');
                if (peek() == '}') {
                    get();
                    return;
                }
                while (true) {
                    const std::string key = parse_string();
                    expect(':');
                    const std::string full = prefix.empty() ? key : prefix + "." + key;
                    parse_value(full);
                    if (peek() == ',') {
                        get();
                        continue;
                    }
                    if (peek() == '}') {
                        get();
                        return;
                    }
                    fail("expected ',' or '}'");
                }
            }
        };

        parser reader{text, 0, values};
        reader.parse_object("");
        reader.skip();
        if (reader.index != text.size()) {
            throw std::invalid_argument("trailing json");
        }
    }

    static std::string xml_key(const std::vector<std::string>& stack) {
        if (stack.size() <= 1) {
            return stack.empty() ? std::string() : stack.back();
        }
        std::string key = stack[1];
        for (std::size_t index = 2; index < stack.size(); ++index) {
            key.push_back('.');
            key += stack[index];
        }
        return key;
    }

    static void parse_xml(std::string_view text, std::map<std::string, std::string>& values) {
        std::vector<std::string> stack;
        std::string body;
        std::size_t index = 0;
        auto fail = [](const char* message) { throw std::invalid_argument(message); };
        while (index < text.size()) {
            if (text[index] != '<') {
                body.push_back(text[index++]);
                continue;
            }
            if (text.compare(index, 4, "<!--") == 0) {
                const auto end = text.find("-->", index + 4);
                if (end == std::string_view::npos) {
                    fail("unterminated xml comment");
                }
                index = end + 3;
                continue;
            }
            if (text.compare(index, 2, "<?") == 0) {
                const auto end = text.find("?>", index + 2);
                if (end == std::string_view::npos) {
                    fail("unterminated xml declaration");
                }
                index = end + 2;
                continue;
            }
            ++index;
            const bool closing = index < text.size() && text[index] == '/';
            if (closing) {
                ++index;
            }
            const std::size_t name_start = index;
            while (index < text.size() &&
                   (std::isalnum(static_cast<unsigned char>(text[index])) != 0 || text[index] == '_' ||
                       text[index] == '-' || text[index] == ':')) {
                ++index;
            }
            if (index == name_start) {
                fail("xml tag needs a name");
            }
            const std::string name(text.substr(name_start, index - name_start));
            bool self_closing = false;
            while (index < text.size() && text[index] != '>') {
                if (text[index] == '/' && index + 1 < text.size() && text[index + 1] == '>') {
                    self_closing = true;
                    break;
                }
                ++index;
            }
            if (index >= text.size()) {
                fail("unterminated xml tag");
            }
            if (self_closing) {
                index += 2;
                stack.push_back(name);
                values[xml_key(stack)] = "";
                stack.pop_back();
                body.clear();
                continue;
            }
            ++index;
            if (!closing) {
                stack.push_back(name);
                body.clear();
                continue;
            }
            if (stack.empty() || stack.back() != name) {
                fail("mismatched xml tag");
            }
            const std::string text_value = trim(body);
            if (!text_value.empty()) {
                values[xml_key(stack)] = text_value;
            }
            stack.pop_back();
            body.clear();
        }
        if (!stack.empty()) {
            fail("unclosed xml tag");
        }
    }

    std::map<std::string, std::string> values_;
};

}  // namespace application
}  // namespace boost

#endif
