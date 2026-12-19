# Boost.Application (0.4.12)

[![coverage](https://github.com/fbfeix/Boost.Application/actions/workflows/coverage.yml/badge.svg?branch=master)](https://github.com/fbfeix/Boost.Application/actions/workflows/coverage.yml)

Header-only C++20 library in the namespace `boost::application`. It was not reviewed for the Boost collection and is not part of the Boost distribution.

Server mode on POSIX is a daemon: double fork, new session, working directory `/`, standard streams on `/dev/null`. `launch<common>` stays in the foreground. With `BOOST_APPLICATION_WASM` set, server mode does not fork.

The headers a translation unit includes decide which code is compiled. `<boost/application.hpp>` pulls in neither a config parser nor the update header.

## Build and test

CMake in this repository builds the tests and one example. It does not install a library target, and it does not choose the SHA-256 backend.

```bash
cmake -S . -B build
cmake --build build -j 2
ctest --test-dir build --output-on-failure --parallel 2
```

Required: CMake 3.16, a C++20 compiler, and Boost.Filesystem, System and Thread. When the matching headers and libraries are present, the build also tests Program_options, Boost.JSON, OpenSSL and Nettle. libsodium is tested the same way.

GitHub Actions runs that suite with `--coverage` on Ubuntu 24.04. The job fails when line coverage of the compiled `include/boost/application` headers drops below 90%. The badge is the result of that job. It is not a stored percentage.

## Documentation

* [Configuration sources](doc/sources.md) — `load` takes a tag. INI, XML and PropertyTree JSON fill a string map or a `BOOST_DESCRIBE_STRUCT` class. Boost.JSON uses `value_to`. Program_options writes the caller's `variables_map`. A parser that is not included is not compiled.
* [Application updates](doc/update.md) — full image or delta. The package carries the SHA-256 of the file `install` writes, then the file is renamed over the destination. OpenSSL, libsodium or Nettle is used when that header is already included. Otherwise the built-in digest is used. `update_service` re-executes the running program.
* [Server example](example/simple_server_application.cpp) — `load(program_options_config)` before `launch<server>`, and `application_sha256` written into the log. `--log` is stored as an absolute path because the daemon then changes directory to `/`.

The Quickbook sources under `doc/` are the older handbook. Rendering them expects a Boost superproject and Doxygen XML, which this tree does not produce. The Markdown files above are the pages GitHub renders.

From 0.4.10 the plug-in module lives in [Boost.DLL](https://github.com/apolukhin/Boost.DLL).

## License

Distributed under the [Boost Software License, Version 1.0](http://www.boost.org/LICENSE_1_0.txt).

Renato Tegon Forti wrote the library. Vicente J. Botet Escriba, Benjamin Dieckmann, Rodrigo Madera and Antony Polukhin contributed to the original tree.
