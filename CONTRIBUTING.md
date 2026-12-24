# Contributing to Henyali (হেঁয়ালি)

Thank you for contributing! Henyali is Apache-2.0 open source and welcomes bug reports, documentation improvements, security audits, and pull requests.

## Prerequisites

- **Web & Docs:** [Bun](https://bun.sh/) (`>= 1.2`)
- **Optional Cloud Auth Broker:** [Deno](https://deno.com/) (`>= 1.42`)
- **C++20 Core / Desktop / Server:** CMake `>= 3.25`, Ninja, `vcpkg`, OpenSSL 3.2+, and Visual Studio 2022 (Windows) or GCC 13+/Clang 17+ (Linux)

## Development Commands

```bash
# 1. Shared Vue 3 UI (web/)
cd web
bun install
bun run typecheck
bun run test
bun run build

# 2. Landing Page & User Docs (site/)
cd ../site
bun install
bun run docs:dev
bun run docs:build

# 3. Optional Cloud Auth Broker (apps/cloud-auth/)
cd ../apps/cloud-auth
deno task check
deno task test

# 4. Native C++20 Build & Tests (Windows MSVC Developer Prompt)
cmake --preset windows-msvc-release -DCMAKE_CXX_COMPILER=cl
cmake --build --preset windows-msvc-release
ctest --preset windows-msvc-release --output-on-failure
```

## Contribution Guidelines

1. **Preserve Zero-Knowledge Guarantees:** Never send passphrases, recovery keys, DEKs, plaintext secrets, or vault bytes to any server or log/notification output.
2. **Preserve Golden Crypto Vectors:** Changes to `vault_envelope` or crypto primitives must pass both Catch2 C++ tests and Vitest browser tests against `tests/vectors/`.
3. **Permissive Dependencies Only:** Do not introduce GPL/LGPL dependencies.
4. **Zero Warnings:** C++ builds must remain warning-free under `/W4 /WX` (MSVC) and `-Wall -Wextra -Wpedantic -Werror` (GCC/Clang).
5. **No Secrets in PRs:** Never commit `.env`, OAuth JSON files, DPAPI blobs, or real credentials.

By contributing, you agree that your contributions are licensed under the **Apache License 2.0**.
