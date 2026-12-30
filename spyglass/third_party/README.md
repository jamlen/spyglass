# Third-party code

Copied unchanged, each with its licence:

| Library | Version | Source | Licence |
|---|---|---|---|
| nlohmann/json | 3.12.0 | `json.hpp` from the `v3.12.0` release of github.com/nlohmann/json (SHA-256 `aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63`) | MIT, `nlohmann/LICENSE.MIT` |
| json-schema-validator | 2.4.1 | `src/` of the `2.4.1` tag tarball of github.com/pboettch/json-schema-validator (SHA-256 `0c8bf7ba59bd50e312d82da4bab1d49cf3e2211cfbd659472f9c90505d2a4e4c`), without its `CMakeLists.txt` | MIT, `json-schema-validator/LICENSE` |
| miniz | 3.1.1 | `miniz.c`, `miniz.h` and `LICENSE` from `miniz-3.1.1.zip` of the `3.1.1` release of github.com/richgel999/miniz (SHA-256 `cb28402bb2af93bdc331b60d16807e89727d1712a2d0a7ba0cac79a3e406fe40`) | MIT, `miniz/LICENSE` |
| spdlog | 1.17.0 | `include/` of the `v1.17.0` tag tarball of github.com/gabime/spdlog (SHA-256 `d8862955c6d74e5846b3f580b1605d2428b11d97a410d86e2fb13e857cd3a744`), used header-only | MIT, `spdlog/LICENSE` |
| doctest | 2.5.3 | `doctest/doctest.h` at tag `v2.5.3` of github.com/doctest/doctest (SHA-256 `cfd518a3ef90f67e1f3ba514df23fb3627437de1a2feeba78cf5062a40021421`) | MIT, `doctest/LICENSE.txt` |

Not copied here, at 14 MB, but downloaded by the first Windows build into `~/.webview2-sdk` (or the folder in
`WEBVIEW2_SDK_DIR`) and checked against its hash by `cmake/webview2.cmake`:

| Library | Version | Source | Licence |
|---|---|---|---|
| WebView2 SDK | 1.0.4443.33 | NuGet package `Microsoft.Web.WebView2` (SHA-256 `a570cb0767db31c525040c4f889aa32cedbd71ff92d5fc2e0e98b85f9530d44b`): `WebView2.h` and `WebView2LoaderStatic.lib` | BSD-3-Clause, `webview2/LICENSE.txt` |

`CMakeLists.txt` here is ours: it builds them without the project's warning flags.

quicktype, which generates the protocol types, is pinned in `protocol/package.json` and never shipped.
