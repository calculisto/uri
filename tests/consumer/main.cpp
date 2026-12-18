#include <calculisto/uri/uri.hpp>
    using calculisto::uri::parse_uri;
    using calculisto::uri::recompose;
    using calculisto::uri::resolve;

    int
main ()
{
    // An example of RFC 3986 § 5.4.1, parsed by PEGTL (the dependency).
    return recompose (resolve (parse_uri ("http://a/b/c/d;p?q"), "../g"))
            == "http://a/b/g"
        ? 0
        : 1;
}
