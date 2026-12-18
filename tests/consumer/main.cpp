#include <calculisto/uri/uri.hpp>
    using calculisto::uri::resolve;
    using calculisto::uri::uri_t;

    int
main ()
{
    // An example of RFC 3986, section 5.4.1.
    return resolve (uri_t { "http://a/b/c/d;p?q" }, "../g").string ()
            == "http://a/b/g"
        ? 0
        : 1;
}
