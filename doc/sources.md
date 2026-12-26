# Configuration sources

The parser you use is chosen by the type you pass to `load`. Each type lives in its own header. A translation unit that does not include that header does not compile that parser. `<boost/application.hpp>` includes none of them.

The values themselves are ordinary runtime data. `configuration` is a mutable string map. Boost.Program_options' `variables_map` stays mutable too, because that is the type the caller owns. Copy the values out when the application wants them fixed. The list of command-line options is the caller's `options_description`. It is not stored in the library.

The same text is in the Quickbook manual as `doc/sources.qbk`.

## Server mode

`launch<server>` is the daemon on POSIX. The implementation double-forks, starts a new session, sets the working directory to `/` and points the standard streams at `/dev/null`. Windows server mode is a service, as before.

When the context holds a `configuration` and the application has `setup(const configuration&)`, server mode calls `setup` before the fork. Load a relative path before `launch`, or inside `setup`. After `operator()` starts, the working directory is `/`.

`launch<common>` stays in the foreground. It does not call `setup`.

With `BOOST_APPLICATION_WASM` set, server mode does not fork and does not install signal handlers.

## INI, JSON and XML

These three headers use Boost.PropertyTree and flatten the tree into `configuration`. A key is the path of the node, joined with `.`. Empty nodes are left out. The parsers are:

```cpp
#include <boost/application/aspects/ini_config.hpp>
#include <boost/application/aspects/json_config.hpp>
#include <boost/application/aspects/xml_config.hpp>
```

```cpp
std::ifstream input("app.ini");
auto cfg = std::make_shared<boost::application::configuration>(
    boost::application::load(boost::application::ini_config{}, input));
context.insert<boost::application::configuration>(cfg);
```

Pass `json_config{}` or `xml_config{}` the same way. One translation unit compiles only the headers it includes.

An INI section `[server]` and a key `port` become `server.port`. A JSON object `{"server":{"port":"80"}}` becomes the same key. JSON numbers and booleans are stored as text, so `82` is the string `"82"`. XML keeps the document element in the path: `<root><port>80</port></root>` is `root.port`. Attributes and comments are skipped.

A stream that failed to open is an error: `load` throws the `ini_parser_error`, `json_parser_error` or `xml_parser_error` of PropertyTree. An INI file that is present but empty is an empty `configuration`.

## A described class

The same three tags also write into a class marked with `BOOST_DESCRIBE_STRUCT`. The member name is the key. A nested described member is a section or an object. A missing key keeps the value already in the object. Public inherited members are included. `bool` accepts `true`, `false`, `yes`, `no`, `1` and `0`. A described enum accepts its enumerator name.

```cpp
struct server_section {
    int port = 8080;
    std::string name = "demo";
};
BOOST_DESCRIBE_STRUCT(server_section, (), (port, name))

struct app_config {
    server_section server;
    int retries = 3;
};
BOOST_DESCRIBE_STRUCT(app_config, (), (server, retries))

app_config cfg;
boost::application::load(boost::application::ini_config{}, input, cfg);
```

`json_config` is still PropertyTree: the number is text and then converted into the member. The XML document element is skipped unless it is itself a member, so `<root><port>80</port></root>` fills a class that has `port`. Any other name that is not a member is ignored together with its content. A failed conversion leaves `cfg` unchanged.

## Boost.JSON

Boost.JSON is a different library from PropertyTree. Include it only when the call uses `boost_json_config`, and link `boost_json`.

```cpp
#include <boost/application/aspects/boost_json_config.hpp>

app_config cfg;
boost::application::load(boost::application::boost_json_config{}, input, cfg);
```

`load` calls `boost::json::value_to`. Numbers stay numbers. Every described member has to be present, and an extra key is an error. On failure `cfg` stays as it was.

## Program_options

```cpp
#include <boost/application/aspects/program_options.hpp>
```

```cpp
boost::program_options::options_description description("options");
description.add_options()
    ("config", boost::program_options::value<std::string>(), "config file");

boost::program_options::variables_map variables;
boost::application::load(
    boost::application::program_options_config{}, arguments, description, variables);
```

`arguments` is the `args` aspect. `load` drops `argv[0]` and runs `command_line_parser` on the rest. The same call works for `launch<server>` and `launch<common>`. A program that never names `program_options_config` does not need to link `boost_program_options`.

`example/simple_server_application.cpp` does this before `launch<server>`. `--help` prints the options and returns. `--log` is made absolute and stored on the `configuration` aspect, because the daemon then changes directory to `/`. The same file writes `application_sha256("simple_server_application")` into that log. No crypto header is included there, so the digest is the built-in one.

The usual split is to read the file path from the command line, then load that file:

```cpp
std::ifstream input(variables["config"].as<std::string>());
auto cfg = std::make_shared<boost::application::configuration>(
    boost::application::load(boost::application::ini_config{}, input));
context.insert<boost::application::configuration>(cfg);

boost::application::auto_handler<myapp> app(context);
return boost::application::launch<boost::application::server>(app, context);
```

That translation unit includes both headers, so it compiles both parsers. A unit that only includes `ini_config.hpp` compiles the INI parser and nothing else.
