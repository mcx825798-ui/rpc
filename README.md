# rpc — A Lightweight C++17 RPC Framework

rpc is a from-scratch RPC framework in modern C++17. It covers the full path of a remote call:
a custom wire protocol, pluggable serialization (JSON or Protocol Buffers), compression and
encryption layers, an `epoll`/`kqueue` reactor server backed by a priority thread pool, and
**ZooKeeper-based service registration and discovery** with client-side load balancing.

It is meant as a compact, readable reference for how the pieces of an RPC system fit together.

---

## Features

- **Custom binary protocol.** Every message carries a fixed header — magic number, body length and a
  sequence ID — so requests and responses can be framed, validated and matched on a single connection.
- **Pluggable serialization.** Payloads can be `nlohmann::json` or any Protobuf message, selected per
  call through `SerializeType::JSON` / `SerializeType::PROTOBUF`.
- **Layered data pipeline.** Serialize → **Zstd compress** → **encrypt** → frame on the way out, and the
  reverse on the way in.
- **High-concurrency network layer.** Non-blocking sockets driven by **`epoll` (edge-triggered) on
  Linux** and **`kqueue` on macOS**, with a connection manager and a configurable connection ceiling.
- **Priority thread pool.** Requests are dispatched off the I/O loop to a singleton thread pool with
  `HIGH` / `NORMAL` / `LOW` task priorities, `std::future` results, batch submission, runtime
  statistics, and pause / resume / graceful shutdown.
- **Service registry & discovery (ZooKeeper).** Servers register themselves under a configurable
  namespace; clients fetch the live server list from ZooKeeper.
- **Client-side load balancing.** Random, round-robin and weighted round-robin strategies behind a
  common `LoadBalancer` interface and factory.
- **Sync and async calls.** `RpcClient::Call<>` for blocking calls and `std::future`-based calls for
  fan-out workloads.
- **Structured error codes.** Categorised error enum (system, network, protocol, service, …) shared by
  client and server.
- **Graceful shutdown.** Signal handlers stop the event loop, close connections and drain the thread pool.
- **Built-in stress tester.** A dedicated `stress_test_client` and `stress_test.sh` wrapper for
  concurrent load generation.

---

## Architecture

```
┌──────────────┐                                         ┌───────────────────────────┐
│  RpcClient   │   framed message over TCP               │        rpc_server         │
│              │  ┌──────────────────────────┐           │                           │
│ Call<Req,Res>│─►│ header | encrypt(zstd(   │──────────►│ epoll / kqueue reactor    │
│ (sync/async) │  │  serialize(request)))    │           │   │  accept / read        │
└──────┬───────┘  └──────────────────────────┘           │   ▼                       │
       │                                                 │ Connection / MessageCycle │
       │ pick server                                     │   │  decode + decrypt     │
       ▼                                                 │   ▼                       │
┌──────────────┐        server list         ┌──────────┐ │ Priority ThreadPool       │
│ LoadBalancer │◄───────────────────────────│ ZooKeeper│◄│   │                       │
│ random / rr /│                            │ registry │ │   ▼                       │
│ weighted     │                            └──────────┘ │ ServiceManager ─► Service │
└──────────────┘                                         └───────────────────────────┘
```

### Source layout

| Path | Responsibility |
|------|----------------|
| `rpc_src/core/` | Executables' entry points (`servers_main`, `client_main`), `RpcClient`, the example `RpcService`, error codes |
| `rpc_src/network/` | Listening socket, `Connection`, `ConnectionManager`, and the `MessageCycle` event loop (`epoll` / `kqueue`) |
| `rpc_src/protocol/` | `RpcHeader`, `RpcRequest`, `RpcResponse` and their (de)serialization |
| `rpc_src/serializer/` | JSON and Protobuf serializers behind a `SerializerManager` |
| `rpc_src/service/` | `Service` interface and the singleton `ServiceManager` (registration, dispatch, async handling) |
| `rpc_src/registry/` | ZooKeeper-backed `ServiceRegistry` |
| `rpc_src/conn_balancer/` | `LoadBalancer` strategies and `ZkConnHandler` (server discovery) |
| `rpc_src/thread_pool/` | Priority thread pool and its singleton wrapper (see its own README) |
| `rpc_src/compress_data/` | Zstd compression helper |
| `rpc_src/encrypt/` | Session-key encryption layer (see [Security notes](#security-notes)) |
| `rpc_src/load_config/` | Typed loaders for the JSON configuration files |
| `rpc_src/tools/` | `stress_test_client` |
| `protos/` | Protobuf definitions and generated code |
| `config/` | Server, client and registry configuration |
| `docs/` | Key-management guide |

---

## Requirements

- C++17 compiler (GCC / Clang), CMake ≥ 3.10
- [vcpkg](https://github.com/microsoft/vcpkg) for dependency management
- A running **ZooKeeper** instance (default `localhost:2181`)

Dependencies (installed through vcpkg): `protobuf`, `abseil`, `nlohmann-json`, `spdlog`, `zstd`,
`cryptopp`, `zookeeper`.

```bash
vcpkg install protobuf abseil nlohmann-json spdlog zstd cryptopp zookeeper
```

Supported platforms: Linux (x86-64) and macOS (Apple Silicon, `arm64`).

---

## Build

```bash
export VCPKG_ROOT=/path/to/vcpkg
./rpc_build.sh
```

`rpc_build.sh` regenerates the Protobuf sources with vcpkg's `protoc`, then configures and builds a
Debug tree under `build/`. Adjust the `VCPKG_ROOT` / `PROTOC` paths at the top of the script to match
your machine. Three executables are produced:

| Binary | Purpose |
|--------|---------|
| `build/rpc_server` | The RPC server |
| `build/rpc_client` | Demo client (sync call + 300 concurrent async calls) |
| `build/stress_test_client` | Load generator used by `stress_test.sh` |

---

## Run

1. **Start ZooKeeper** (for example `zkServer.sh start`).
2. **Start the server** (from the `build/` directory so the relative config path resolves):
   ```bash
   cd build
   ./rpc_server
   ```
3. **Run the client** in another terminal:
   ```bash
   ./rpc_client
   ```

The sample `RpcService` exposes an `Echo` method that returns the request's `message` field along
with a greeting.

### Writing your own service

```cpp
class MyService : public rpc::Service {
 public:
  std::string GetServiceName() const override { return "MyService"; }

  bool HandleRequest(const std::string& method,
                     const std::string& args,
                     std::string& result) override {
    if (method == "Add") {
      auto req = nlohmann::json::parse(args);
      result = nlohmann::json{{"sum", req["a"].get<int>() + req["b"].get<int>()}}.dump();
      return true;
    }
    return false;                       // unknown method
  }
};

// server: register it
rpc::ServiceManager::GetInstance().RegisterService(std::make_shared<MyService>());

// client: call it
nlohmann::json req = {{"a", 1}, {"b", 2}}, res;
client.Call<nlohmann::json, nlohmann::json>("MyService", "Add", req,
                                            rpc::SerializeType::JSON, res);
```

---

## Configuration

Files live in `config/`.

**`rpc_server.json`**

| Key | Meaning |
|-----|---------|
| `servers_ip`, `servers_port` | Listen address (default `0.0.0.0:8989`) |
| `max_connections` | Upper bound on concurrent connections |
| `timeout` | Connection timeout in milliseconds |
| `scheduler.zk_host / zk_port / zk_namespace` | ZooKeeper endpoint and registry namespace |
| `scheduler.retry_interval` | Reconnect interval to ZooKeeper (ms) |
| `thread_pool.core_threads / max_threads / queue_size / keep_alive_time` | Worker pool sizing |
| `load_balance_strategy` | `random`, `round` or `weight` |
| `register_config` | Path to the service-registration file |

**`rpc_client.json`** — ZooKeeper host/port/namespace, target `server_port`, `timeout_ms` and `retry_times`.

**`servers.json`** — service name, version and the list of registry nodes the server announces.

---

## Load testing

```bash
./stress_test.sh                 # 10 concurrent clients × 100 requests each
./stress_test.sh -c 50 -r 200    # 50 clients × 200 requests (10,000 total)
./stress_test.sh -c 20 -t 120    # 20 clients for 120 seconds
```

Other options: `-h/--host`, `-p/--port`, `-o/--output` (results file, default
`stress_test_results.txt`), `-b/--build-dir`, `-v/--verbose`.

---

## Security notes

The transport is wrapped in a two-key scheme: each message is encrypted with a random session key,
and the session key is itself protected by a shared master key (see `docs/MASTER_KEY_GUIDE.md` for
generation and rotation guidance). The cipher implemented in `rpc_src/encrypt/` is a **custom
shift-based algorithm with Base64 encoding** written to demonstrate the layering — despite the class
name `AesEncrypt`, it is *not* AES. For production use, replace it with a vetted library such as
OpenSSL or libsodium (AES-GCM / ChaCha20-Poly1305) and add TLS for transport security.

## Roadmap ideas

- Replace the demonstration cipher with an AEAD cipher / TLS
- Connection heartbeats and idle-connection reaping
- ZooKeeper watchers with a cached server list (instead of refreshing the list on every lookup)
- Unit and integration tests in CI
