# calculisto::uri
A C++20 header-only library to parse URI references, resolve them against a
base URI, and normalize them, as specified by [RFC 3986][rfc3986].

```cpp
#include <calculisto/uri/uri.hpp>
using namespace calculisto::uri;

auto r = uri_reference_t { "http://user@example.com:8080/a/b?q#f" };
// *r.scheme () is "http", r.authority ()->host is "example.com",
// *r.authority ()->port is "8080", r.path () is "/a/b", *r.query () is "q".

auto base = uri_t { "http://a/b/c/d;p?q" };
auto target = resolve (base, "../g");
// target.string () is "http://a/b/g".

auto n = normalize (uri_t { "HTTP://Example.COM/a/./b/../%7euser" });
// n.string () is "http://example.com/a/~user", and
// uri_t { "HTTP://A/%7e" } == uri_t { "http://a/~" }.

try
{
    uri_t { "/relative" };
}
catch (syntax_error_e const& e)
{
    // e.what () is "uri_t: not a URI (no scheme)", e.position is 0.
}
```

## The references
- `uri_reference_t` is a URI reference, a URI or a relative reference,
  parsed from a text by its explicit constructor, which accepts exactly the
  grammar of the RFC (Appendix A), IPv6 and IPvFuture addresses included.
  Its accessors give the components: `scheme ()`, `authority ()`, `query ()`
  and `fragment ()` are `std::optional`, as an absent component differs from
  an empty one (`"a?"` has an empty query, `"a"` none); `path ()` is always
  present, possibly empty. The authority is an `authority_t`: `userinfo`
  (optional), `host`, and `port` (optional, digits, possibly empty).
- `uri_t` is a URI: a reference with a scheme. It derives from
  `uri_reference_t`, and its `scheme ()` is a `std::string`. It is
  constructed from a text, or from a reference with a scheme.
- `string ()` recomposes the text (section 5.3): that of a parsed reference
  is the text parsed, character for character. `without_fragment ()` gives a
  copy without the fragment.
- The components are kept as written, percent-encodings included:
  `percent_decode (text)` decodes them, into bytes (not checked as UTF-8).

## The operations
- `resolve (base, reference)` gives the target URI of a reference, against a
  base URI, by the strict algorithm of section 5.2: a reference with the
  scheme of the base (`"http:g"`) isn't taken as relative. The reference may
  be a `uri_reference_t` or a text.
- `normalize (reference)` gives the syntax-based normalization of section
  6.2.2: the scheme and the host in lower case, the percent-encodings in upper
  case, those of unreserved characters decoded, and the dot segments removed
  from the path of a URI and from an absolute path. It doesn't apply the
  rules of the schemes (section 6.2.3): `"http://a:80/"` and `"http://a/"`
  differ.
- `==` compares the normalized forms, and `std::hash` of a reference or a URI
  is consistent with it, so that references can be keys of unordered
  containers.
- `remove_dot_segments (path)` is the algorithm of section 5.2.4.
- Following the RFC, removing dot segments may leave a path starting with
  `"//"` without an authority: resolving `"/.//c"` against `"a:/b"` gives the
  path `"//c"`. The text of such a reference, `"a://c"`, reads back as
  another one, with an authority.

## Errors
A text that isn't a URI reference, or isn't a URI where one is required, and
an invalid percent-encoding, throw `syntax_error_e`, a
`std::invalid_argument`. Its message names the function and the condition
(e.g. `"uri_t: invalid character in the path"`), `input ()` gives the text,
and `position` the offset of the first character that can't be parsed. Like
the standard exceptions, it is copied without throwing.

Everything is `constexpr`, usable in constant expressions where the compiler
and the standard library allow it. gcc 13 and 14, and clang-cl with
Microsoft's library, rejected those tried (parsing, resolving, comparing);
gcc 16, clang and MSVC accepted them.

## Dependencies
- A C++20 compiler.
- [CMake](https://cmake.org) 3.25 or later, to install the library or run the
  tests.
- To run the tests, the [doctest](https://github.com/doctest/doctest) library,
  version 2.5 or later. If it isn't installed, CMake downloads it.

## Installation
This is a header-only library. It can be used in any of these ways:
- copy the `include` directory where your compiler can find it;
- from a CMake project, with `add_subdirectory` or `FetchContent`, then link to
  the `calculisto::uri` target;
- install it with CMake:
  ```
  cmake --preset dev
  cmake --install build/dev --prefix <directory>
  ```
  then, from a CMake project:
  ```cmake
  find_package (calculisto_uri 0.1 REQUIRED)
  target_link_libraries (<target> PRIVATE calculisto::uri)
  ```
  adding `<directory>` to `CMAKE_PREFIX_PATH` if it isn't a standard location.

## Tests
To configure, build and run the tests with the default compiler, execute
```
cmake --workflow --preset dev
```
in the root directory of the project. The tests are compiled with warnings as
errors, and run with the address sanitizer and, except with MSVC and clang-cl,
the undefined behavior sanitizer. They also check that the installed library
can be used with `find_package`.

With clang-cl, the address sanitizer doesn't detect the use of the stack after
a return: its instrumentation crashes a function whose catch handler is left
by an exception ([llvm/llvm-project#215376][215376]).

Other presets select a compiler: `gcc`, `clang`, `clang-libcxx`, and on
Windows `msvc` and `clang-cl`. `cmake --list-presets=workflow` lists them.

## License
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

## Affiliation
This material is developed by the Numerical Modelling platform at the
Institut des Sciences de la Terre d'Orléans (https://www.isto-orleans.fr),
a joint laboratory of the University of Orléans (https://www.univ-orleans.fr),
the french National Center For Scientific Research (https://www.cnrs.fr) and
the french Geological Survey (https://www.brgm.fr).

[![logo ISTO][isto-logo]][isto] &emsp;
[![logo CNRS][cnrs-logo]][cnrs] &emsp;
[![logo UO][uo-logo]][uo] &emsp;
[![logo BRGM][brgm-logo]][brgm]

[isto-logo]: https://calcul-isto.cnrs-orleans.fr/logos/isto-156.png
[isto]: https://www.isto-orleans.fr
[cnrs-logo]: https://calcul-isto.cnrs-orleans.fr/logos/cnrs-128.png
[cnrs]: https://www.cnrs.fr
[uo-logo]: https://calcul-isto.cnrs-orleans.fr/logos/uo-128.png
[uo]: https://www.univ-orleans.fr
[brgm-logo]: https://calcul-isto.cnrs-orleans.fr/logos/brgm-256.png
[brgm]: https://www.brgm.fr
[rfc3986]: https://www.rfc-editor.org/rfc/rfc3986
[215376]: https://github.com/llvm/llvm-project/issues/215376
