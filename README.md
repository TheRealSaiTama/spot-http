# spot-http
Minimal non-blocking HTTP/1.1 static file server using Linux epoll.

[![Build][build-badge]][build-url] [![License][license-badge]][license-url] [![Docker][docker-badge]][docker-url]

## Table of Contents
- [Features](#features)
- [Quickstart](#quickstart)
- [Docker](#docker)
- [Benchmarks](#benchmarks)
- [Design](#design)
- [Configuration & Behavior](#configuration--behavior)
- [Performance Notes](#performance-notes)
- [CI](#ci)
- [Roadmap](#roadmap)
- [License](#license)
- [Acknowledgments](#acknowledgments)

## Features
- HTTP/1.1 GET and HEAD
- Keep-alive connection handling
- MIME detection by extension
- 404 for missing or invalid paths
- Directory traversal guards (“..”)
- Zero-copy file bodies via `sendfile(2)`
- Single executable (C++17)

## Quickstart

### Requirements
- Linux with epoll
- CMake ≥ 3.15, GCC/Clang with C++17
- Optional: Node.js (for benchmarks)

### Build
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

### Run
```bash
./build/spot-http 8080 public
```

### Smoke
```bash
curl -i http://127.0.0.1:8080/
curl -I http://127.0.0.1:8080/index.html
curl -i http://127.0.0.1:8080/nope
```

## Docker

### Build and Run
```bash
docker build -t spot-http .
docker run --rm -p 8080:8080 spot-http
```

## Benchmarks

| Metric              | Value                         |
|---------------------|-------------------------------|
| Throughput (avg)    | 2927 req/s                    |
| Latency P95         | 47 ms                         |
| Latency P99         | 47 ms                         |
| Total               | 88k requests / 30s, 22.7 MB read |

Command:
```bash
npx autocannon -c 128 -d 30 http://127.0.0.1:8080/index.html
```

Machine: <fill in CPU/RAM/OS>

Note: loopback.

## Design
- One-thread, event-driven loop using `epoll`.
- Non-blocking listener and client sockets.
- Accepts connections, sets `TCP_NODELAY`.
- Reads request, parses start line and headers.
- Routes to a file under `doc_root` with guards.
- Sends headers; uses `sendfile` for GET bodies; HEAD sends headers only.
- Keeps connection open unless `Connection: close` or error.

```
accept → read → parse → route
        ↓          ↓
      headers ← content-type
        ↓
 sendfile (GET) / headers only (HEAD)
        ↓
    keep-alive or close
```

## Configuration & Behavior
- CLI args: `port`, `doc_root` (defaults: `8080`, `./public`)
- HTTP:
  - Supports GET and HEAD
  - Keep-alive by default; closes on `Connection: close`
  - MIME by file extension
  - Errors: 404 for not found, traversal attempts, and unsupported methods

## Performance Notes
- Build flags: `-O3 -march=native -flto -DNDEBUG`
- `TCP_NODELAY` set on client sockets
- `sendfile` used for file bodies
- Suggestions:
  - Avoid per-request logging
  - Use a large accept backlog
  - Enable `SO_REUSEADDR` on the listener

## CI
- GitHub Actions workflow builds a Release binary on Linux and runs a curl-based smoke test against a live instance.

## Roadmap
- Range requests (206)
- Conditional GET (ETag/Last-Modified)
- Timeouts and connection limits
-	Optional access/metrics logging
- Directory listing (configurable)

## License
MIT

## Acknowledgments
Thanks to the Linux man-pages for epoll and sendfile documentation.
