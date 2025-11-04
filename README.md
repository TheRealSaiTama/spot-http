# spot-http
> Minimal, epoll-powered HTTP/1.1 static file server written in modern C++17.

[![Build with CMake][badge-build]][link-cmake]
[![C++17][badge-cpp]][link-cpp]
[![Docker Image][badge-docker]][link-docker]
[![License: MIT][badge-license]][link-license]

---

## Contents
- [Highlights](#highlights)
- [Getting Started](#getting-started)
- [Command-Line Interface](#command-line-interface)
- [Project Layout](#project-layout)
- [Architecture Cheat Sheet](#architecture-cheat-sheet)
- [Docker](#docker)
- [Benchmarking](#benchmarking)
- [Performance Tuning](#performance-tuning)
- [Troubleshooting](#troubleshooting)
- [Roadmap Ideas](#roadmap-ideas)
- [License & Credits](#license--credits)

## Highlights
- HTTP/1.1 GET and HEAD with keep-alive by default.
- Static file serving with MIME detection and directory traversal guards.
- Zero-copy responses via `sendfile(2)` for fast file delivery.
- Lean single binary; no runtime dependencies beyond the standard C++ runtime.
- Build from source or run via container in just a few commands.

## Getting Started

### Prerequisites
- Linux with epoll support.
- CMake >= 3.15 and a C++17-capable compiler (GCC or Clang).
- Optional: Node.js >= 18 for the load-testing helper.

### Build
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

### Run
```bash
./build/spot-http 8080 public
```
The defaults are port `8080` and document root `./public`, so you can also launch the binary with no arguments.

### Quick Smoke Test
```bash
curl -i http://127.0.0.1:8080/
curl -I http://127.0.0.1:8080/index.html
curl -i http://127.0.0.1:8080/nope
```

## Command-Line Interface

| Argument  | Default   | Description                                      |
|-----------|-----------|--------------------------------------------------|
| `port`    | `8080`    | TCP port to listen on.                           |
| `docroot` | `./public`| Directory served as the root for static assets.  |

Incoming requests inherit keep-alive unless the client sends `Connection: close`. HEAD requests return headers only; GET streams headers followed by file contents via `sendfile(2)`.

## Project Layout
- `src/server.cpp` – event loop, request parsing, response handling, and `main`.
- `src/http.hpp` – helpers for case folding, trimming, MIME detection, and traversal checks.
- `public/` – default static assets (served as-is).
- `bench/bench.js` – `autocannon` harness for generating load.
- `CMakeLists.txt` – release-oriented build configuration.
- `Dockerfile` – multi-stage image that compiles and ships the binary.

## Architecture Cheat Sheet

Event-driven, single-threaded design built around Linux epoll:

```
client socket → accept() → set non-blocking + TCP_NODELAY
       │
       ▼
┌──────────────┐   EPOLLIN           ┌──────────────────────────────┐
│ epoll_wait() │ ───────────► read() │ accumulate request in rbuf   │
└─────┬────────┘                     │ parse start line + headers   │
      │                              └──────────────────────────────┘
      │ EPOLLOUT ┌──────────────────────────────────────────────────┐
      └────────► │ write headers → optional sendfile() for body     │
                 └──────────────────────────────────────────────────┘
```

- Guards against `..` traversal before joining with the document root.
- Automatically toggles between keep-alive and connection close per request.
- Uses `sendfile(2)` for GET bodies to avoid extra copies through user space.

## Docker

Build and run the containerized server:
```bash
docker build -t spot-http .
docker run --rm -p 8080:8080 spot-http
```

Mount your own assets by overriding the container docroot:
```bash
docker run --rm -p 8080:8080 -v "$(pwd)/public:/srv/public:ro" spot-http spot-http 8080 public
```

## Benchmarking

A lightweight helper is available under `bench/bench.js`. It wraps `autocannon` and prints structured results.

```bash
# install autocannon once (optional if you have npx)
npm install -g autocannon

# run the bundled script against a live server
node bench/bench.js http://127.0.0.1:8080/index.html

# or use npx directly
npx autocannon -c 128 -d 30 http://127.0.0.1:8080/index.html
```

Sample payload:
```json
{
  "req_s_avg": 2927,
  "p95": 47,
  "p99": 47,
  "bytes_s": 2385408
}
```
Benchmark numbers depend heavily on hardware and whether you test over loopback; treat the sample above as a reference point, not a commitment.

## Performance Tuning
- Build with `-O3 -march=native -flto -DNDEBUG` (already set in `CMakeLists.txt`).
- Keep the server close to your content to minimize disk latency; pre-warm page cache where possible.
- Consider running behind `SO_REUSEPORT` sockets or a front proxy if you need multi-core scaling.
- Reduce per-request logging or other synchronous I/O in high-throughput scenarios.

## Troubleshooting
- **Permission denied** – confirm the chosen port is >= 1024 or run with proper privileges.
- **Blank responses** – ensure the requested asset exists under `docroot`; the server responds 404 otherwise.
- **Stuck connections** – verify clients are not sending HTTP/2 or TLS; spot-http only speaks plain HTTP/1.1.

## Roadmap Ideas
- Range/partial content responses (206).
- Conditional GET support (ETag/Last-Modified).
- Request timeouts and connection pooling limits.
- Optional structured access logging and metrics.
- Directory listing toggle for auto-indexing.

## License & Credits
- Licensed under the MIT license.
- Inspired by the Linux `epoll(7)` and `sendfile(2)` man pages—thanks to everyone who keeps that documentation stellar.

[badge-build]: https://img.shields.io/badge/build-CMake-1f6feb?logo=cmake&logoColor=white
[badge-cpp]: https://img.shields.io/badge/C%2B%2B-17-00599C?logo=c%2B%2B&logoColor=white
[badge-docker]: https://img.shields.io/badge/container-Docker-2496ED?logo=docker&logoColor=white
[badge-license]: https://img.shields.io/badge/license-MIT-2ea44f
[link-cmake]: #getting-started
[link-cpp]: #highlights
[link-docker]: #docker
[link-license]: #license--credits
