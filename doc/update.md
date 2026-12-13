# Application updates

Include `<boost/application/aspects/update.hpp>` only in the translation unit that installs a package. `<boost/application.hpp>` does not pull it in.

The caller supplies the bytes. A file, a download or a neighbouring process can fill the stream. The library checks the package, writes a temporary file beside the destination and renames it into place. A failed check leaves the destination unchanged. The previous permissions are kept.

The same text is in the Quickbook manual as `doc/update.qbk`.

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

A delta payload is a sequence of operations. `1` is followed by a little-endian offset and length copied from the current file. `2` is followed by a little-endian length and that many new bytes. One operation may not grow the result past `update_limits::max_bytes`, which defaults to 64 MiB.
