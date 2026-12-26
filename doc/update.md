# Application updates

Include `<boost/application/aspects/update.hpp>` only in the translation unit that installs a package. `<boost/application.hpp>` does not pull it in.

The caller supplies the bytes. A file, a download or a neighbouring process can fill the stream. The library checks the package, writes a temporary file beside the destination and renames it into place. The temporary file is new, has an unpredictable name and is private to the user of the process until the hash has been checked and the bytes are written. A failed check leaves the destination unchanged. The previous permissions are kept.

The same text is in the Quickbook manual as `doc/update.qbk`.

## Trust

The hash finds a damaged package. It does not prove who built it: whoever can change the package can also change the hash inside it. The library does not check a signature. When a package comes over a network, verify a signature over the package bytes with a key the application already has, and call `install` only after that. HTTPS protects the transfer, not a compromised server.

## Hash

The 32 bytes are SHA-256. The implementation is the type of `application_sha256`, chosen when this header is compiled into the translation unit. The library is header-only, so CMake does not make that choice.

`pack` and `install` are templates on a function object. The overloads that omit it pass `application_sha256`. Passing `openssl_sha256_t{}`, `sodium_sha256_t{}`, `nettle_sha256_t{}` or `builtin_sha256_t{}` instantiates that backend instead. The object returns `std::array<std::uint8_t, 32>`.

Define one of `BOOST_APPLICATION_SHA256_BUILTIN`, `BOOST_APPLICATION_SHA256_OPENSSL`, `BOOST_APPLICATION_SHA256_SODIUM` or `BOOST_APPLICATION_SHA256_NETTLE` to select the type of `application_sha256`. Two of those macros together are a compile error. The named header is included even if the application has not included it yet.

With no such macro, a crypto library already included in this translation unit is used, in this order: OpenSSL (`OPENSSL_VERSION_NUMBER`), libsodium (`SODIUM_VERSION_STRING`, `sodium_H` or `crypto_hash_sha256_H`), Nettle (`NETTLE_SHA2_H_INCLUDED`). A header that merely exists on disk is ignored, so the update does not add a link dependency by itself. When none of those headers is included, `application_sha256` has type `builtin_sha256_t`.

Every translation unit that includes `update.hpp` has to give `application_sha256` the same type.

## Full and delta

`full_update` carries the whole new file. `delta_update` carries copy and insert operations against the current file. Both end with the SHA-256 of the file that `install` writes. `pack` builds either package.

```cpp
const std::string package = boost::application::pack(
    boost::application::delta_update{}, current_bytes, next_bytes);

std::istringstream input(package);
boost::application::install(
    boost::application::delta_update{}, input, current_path, destination);
```

`install(stream, destination, current)` reads the kind from the package. A full package does not read `current`. A copy operation is emitted for a run of at least 8 identical bytes. Shorter shared pieces are inserted. The hash is of the result, so a delta that does not match the current file is refused.

## The running application

`update_service` takes the executable path from the `path` aspect, or from the same path implementation when the aspect is absent. Arguments come from the `args` aspect.

```cpp
boost::application::update_service service(context);
service.install(package);
service.restart();
```

`restart` re-executes that executable with those arguments. The same process image is replaced. `launch<server>` daemonizes again on the next start. Call `install` with an absolute path: after the daemon starts, the working directory is `/`.

## Package

```text
4 bytes   BAUP
1 byte    version 1
1 byte    kind: 1 full, 2 delta
32 bytes  SHA-256 of the installed file
payload
```

A delta payload is a sequence of operations. `1` is followed by a little-endian offset and length copied from the current file. `2` is followed by a little-endian length and that many new bytes. One operation may not grow the result past `update_limits::max_bytes`, which defaults to 64 MiB. The current file may not be larger than that either. `install` stops reading a full package after `max_bytes` and the header. A delta may be up to three times as large, because many short copies cost more than the bytes they stand for.

`pack` compares at most 64 places in the current file for each position, so a delta is not always the smallest possible one. It needs about six times the size of the current file in memory.
