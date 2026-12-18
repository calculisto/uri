#include <doctest/doctest.h>
#include <calculisto/uri/uri.hpp>
    using calculisto::uri::normalize;
    using calculisto::uri::percent_decode;
    using calculisto::uri::remove_dot_segments;
    using calculisto::uri::resolve;
    using calculisto::uri::syntax_error_e;
    using calculisto::uri::uri_reference_t;
    using calculisto::uri::uri_t;
#include <cstddef>
#include <functional>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
    // The components of a reference on one line, "-" for an absent one:
    // "scheme|userinfo|host|port|path|query|fragment".
        std::string
    describe (uri_reference_t const& r)
    {
        auto show = [] (std::optional <std::string> const& s)
        {
            return s ? *s : std::string { "-" };
        };
            auto const&
        a = r.authority ();
        return
              show (r.scheme ())
            + "|" + (a ? show (a->userinfo) : "-")
            + "|" + (a ? a->host : "-")
            + "|" + (a ? show (a->port) : "-")
            + "|" + r.path ()
            + "|" + show (r.query ())
            + "|" + show (r.fragment ());
    }

    // The error thrown by f, if it throws syntax_error_e.
        template <class Function>
        std::optional <syntax_error_e>
    error_of (Function f)
    {
        try
        {
            f ();
        }
        catch (syntax_error_e const& e)
        {
            return e;
        }
        return std::nullopt;
    }

    // The base of the examples of RFC 3986, section 5.4.
        constexpr char const*
    rfc_base = "http://a/b/c/d;p?q";
} // namespace

TEST_CASE("parsing valid references")
{
    // A text, and its components (see describe).
        std::pair <char const*, char const*> const
    valid[] = {
        { "http://u@a:8/p?q#f", "http|u|a|8|/p|q|f" },
        { "", "-|-|-|-||-|-" },
        { "g", "-|-|-|-|g|-|-" },
        { "./a:b", "-|-|-|-|./a:b|-|-" },
        { "a/b:c", "-|-|-|-|a/b:c|-|-" },
        { "?", "-|-|-|-|||-" },
        { "#", "-|-|-|-||-|" },
        { "?#", "-|-|-|-|||" },
        { "//", "-|-||-||-|-" },
        { "///", "-|-||-|/|-|-" },
        { "file:///etc/x", "file|-||-|/etc/x|-|-" },
        { "http://a:/", "http|-|a||/|-|-" },
        { "http://@a", "http||a|-||-|-" },
        { "http://u:p:w@a", "http|u:p:w|a|-||-|-" },
        { "urn:a:b", "urn|-|-|-|a:b|-|-" },
        { "a+b-c.d:", "a+b-c.d|-|-|-||-|-" },
        { "a:/b//c", "a|-|-|-|/b//c|-|-" },
        { "a?b/c?d", "-|-|-|-|a|b/c?d|-" },
        { "a#b/c?d", "-|-|-|-|a|-|b/c?d" },
        { "a?b#c", "-|-|-|-|a|b|c" },
        { "http://a/%7e%2F", "http|-|a|-|/%7e%2F|-|-" },
        { "http://%41/", "http|-|%41|-|/|-|-" },
        // Not IPv4 addresses, but valid reg-names.
        { "http://1.2.3.4x/", "http|-|1.2.3.4x|-|/|-|-" },
        { "http://1.2.3.256/", "http|-|1.2.3.256|-|/|-|-" },
        { "http://[::]", "http|-|[::]|-||-|-" },
        { "http://[::1]:80", "http|-|[::1]|80||-|-" },
        { "http://[1:2:3:4:5:6:7:8]", "http|-|[1:2:3:4:5:6:7:8]|-||-|-" },
        { "http://[1::8]", "http|-|[1::8]|-||-|-" },
        { "http://[::2:3:4:5:6:7:8]", "http|-|[::2:3:4:5:6:7:8]|-||-|-" },
        { "http://[1:2:3:4:5:6:7::]", "http|-|[1:2:3:4:5:6:7::]|-||-|-" },
        { "http://[1:2:3:4:5:6:1.2.3.4]", "http|-|[1:2:3:4:5:6:1.2.3.4]|-||-|-" },
        { "http://[::255.0.10.199]", "http|-|[::255.0.10.199]|-||-|-" },
        { "http://[ABcd::eF]", "http|-|[ABcd::eF]|-||-|-" },
        { "http://[v1.a:b]", "http|-|[v1.a:b]|-||-|-" },
        { "http://[VaF.!]", "http|-|[VaF.!]|-||-|-" },
    };
    for (auto const& [text, components]: valid)
    {
        CAPTURE(text);
            uri_reference_t const
        r { text };
        CHECK(describe (r) == components);
        CHECK(r.string () == text);
    }
}

TEST_CASE("parsing invalid references")
{
    // As the standard exceptions.
    static_assert (std::is_nothrow_copy_constructible_v <syntax_error_e>);
    static_assert (std::is_nothrow_copy_assignable_v <syntax_error_e>);

    // A text, and the position of the first character that can't be parsed.
        std::pair <std::string_view, std::size_t> const
    invalid[] = {
        { "not a uri", 3 },
        { "http://a/b c", 10 },
        { "g h", 1 },
        { ":a", 0 },
        { "1a:b", 0 },
        { "a_b:c", 1 },
        { "%", 0 },
        { "a%4", 1 },
        { "a%4g", 1 },
        { "http://a/%zz", 9 },
        { "a#b#c", 3 },
        { "a?b[c", 3 },
        { "a#b]c", 3 },
        { "http://a{/", 8 },
        { "http://u@a@b", 10 },
        { "http://u^@a", 8 },
        { "http://a:x/", 9 },
        { "//v:x", 4 },
        { "http://a:8x", 10 },
        { "http://[::1", 7 },
        { "http://[::1]x", 12 },
        { "http://[]", 7 },
        { "http://[1:2:3:4:5:6:7:8:9]", 7 },
        { "http://[1:2:3:4:5:6:7]", 7 },
        { "http://[1::2::3]", 7 },
        { "http://[1:2:3:4:5:6:7:8::]", 7 },
        { "http://[::12345]", 7 },
        { "http://[::1:]", 7 },
        { "http://[:1::]", 7 },
        { "http://[::256.1.1.1]", 7 },
        { "http://[::01.1.1.1]", 7 },
        { "http://[::1.1.1]", 7 },
        { "http://[1.1.1.1::]", 7 },
        { "http://[v.a]", 7 },
        { "http://[vg.a]", 7 },
        { "http://[v1.]", 7 },
        { "http://[v1.%41]", 7 },
    };
    for (auto const& [text, position]: invalid)
    {
        CAPTURE(text);
            auto const
        e = error_of ([&] { uri_reference_t { text }; });
        REQUIRE(e);
        CHECK(e->position == position);
        CHECK(e->input () == text);
    }
        auto const
    e = error_of ([] { uri_reference_t { "g h" }; });
    REQUIRE(e);
    CHECK(std::string { e->what () }
        == "uri_reference_t: invalid character in the path");
}

TEST_CASE("uri_t")
{
    static_assert (std::is_base_of_v <uri_reference_t, uri_t>);
    static_assert (std::is_convertible_v <uri_t, uri_reference_t>);
    // The constructors may throw: they are explicit.
    static_assert (not std::is_convertible_v <std::string_view, uri_t>);
    static_assert (not std::is_convertible_v <char const*, uri_reference_t>);
    static_assert (not std::is_convertible_v <uri_reference_t, uri_t>);
    static_assert (std::is_same_v <
          decltype (std::declval <uri_t const&> ().scheme ())
        , std::string const&
    >);

    CHECK(uri_t { "a:b" }.scheme () == "a");
    CHECK(uri_t { uri_reference_t { "a:b" } }.scheme () == "a");
    for (auto const text: { "a/b", "#foo", "", "//a/b" })
    {
        CAPTURE(text);
            auto const
        e = error_of ([&] { uri_t { text }; });
        REQUIRE(e);
        CHECK(std::string { e->what () } == "uri_t: not a URI (no scheme)");
        CHECK(e->position == 0);
        CHECK(e->input () == text);
        CHECK(error_of ([&] { uri_t { uri_reference_t { text } }; }));
    }
        auto const
    e = error_of ([] { uri_t { "http://a b" }; });
    REQUIRE(e);
    CHECK(std::string { e->what () } == "uri_t: invalid character in the host");
    CHECK(e->position == 8);
}

TEST_CASE("without_fragment")
{
        auto const
    u = uri_t { "http://a/b?q#f" }.without_fragment ();
    static_assert (std::is_same_v <decltype (u), uri_t const>);
    CHECK(u.string () == "http://a/b?q");
    CHECK(not u.fragment ());
    CHECK(uri_reference_t { "g#" }.without_fragment ().string () == "g");
    CHECK(uri_reference_t { "g" }.without_fragment ().string () == "g");
}

TEST_CASE("resolution: the examples of RFC 3986")
{
    // A reference, and its target against rfc_base: section 5.4.1, then
    // section 5.4.2.
        std::pair <char const*, char const*> const
    examples[] = {
        { "g:h", "g:h" },
        { "g", "http://a/b/c/g" },
        { "./g", "http://a/b/c/g" },
        { "g/", "http://a/b/c/g/" },
        { "/g", "http://a/g" },
        { "//g", "http://g" },
        { "?y", "http://a/b/c/d;p?y" },
        { "g?y", "http://a/b/c/g?y" },
        { "#s", "http://a/b/c/d;p?q#s" },
        { "g#s", "http://a/b/c/g#s" },
        { "g?y#s", "http://a/b/c/g?y#s" },
        { ";x", "http://a/b/c/;x" },
        { "g;x", "http://a/b/c/g;x" },
        { "g;x?y#s", "http://a/b/c/g;x?y#s" },
        { "", "http://a/b/c/d;p?q" },
        { ".", "http://a/b/c/" },
        { "./", "http://a/b/c/" },
        { "..", "http://a/b/" },
        { "../", "http://a/b/" },
        { "../g", "http://a/b/g" },
        { "../..", "http://a/" },
        { "../../", "http://a/" },
        { "../../g", "http://a/g" },

        { "../../../g", "http://a/g" },
        { "../../../../g", "http://a/g" },
        { "/./g", "http://a/g" },
        { "/../g", "http://a/g" },
        { "g.", "http://a/b/c/g." },
        { ".g", "http://a/b/c/.g" },
        { "g..", "http://a/b/c/g.." },
        { "..g", "http://a/b/c/..g" },
        { "./../g", "http://a/b/g" },
        { "./g/.", "http://a/b/c/g/" },
        { "g/./h", "http://a/b/c/g/h" },
        { "g/../h", "http://a/b/c/h" },
        { "g;x=1/./y", "http://a/b/c/g;x=1/y" },
        { "g;x=1/../y", "http://a/b/c/y" },
        { "g?y/./x", "http://a/b/c/g?y/./x" },
        { "g?y/../x", "http://a/b/c/g?y/../x" },
        { "g#s/./x", "http://a/b/c/g#s/./x" },
        { "g#s/../x", "http://a/b/c/g#s/../x" },
        // Strict.
        { "http:g", "http:g" },
    };
        uri_t const
    base { rfc_base };
    for (auto const& [reference, target]: examples)
    {
        CAPTURE(reference);
        CHECK(resolve (base, reference).string () == target);
        CHECK(
               resolve (base, uri_reference_t { reference }).string ()
            == target
        );
    }
}

TEST_CASE("resolution: other cases")
{
    // A base, a reference, and its target, by the algorithm of section 5.2.
        std::tuple <char const*, char const*, char const*> const
    cases[] = {
        // Empty segments are kept.
        { "http://x/y", "a//b/../c", "http://x/a//c" },
        // Above the root of a path without "/".
        { "urn:a/b", "../../g", "urn:/g" },
        { "urn:a/b", "../g", "urn:/g" },
        { "urn:a", "b", "urn:b" },
        { "a:", "b", "a:b" },
        // A base with an authority and an empty path.
        { "http://a", "b", "http://a/b" },
        { "http://a", "?q", "http://a?q" },
        // Empty components are kept.
        { rfc_base, "?", "http://a/b/c/d;p?" },
        { rfc_base, "#", "http://a/b/c/d;p?q#" },
        { rfc_base, "g?", "http://a/b/c/g?" },
        { rfc_base, "//", "http://" },
        { "file:///etc/x", "y", "file:///etc/y" },
        // The fragment of the base is ignored.
        { "http://a/b#f", "", "http://a/b" },
        { "http://a/b#f", "#g", "http://a/b#g" },
    };
    for (auto const& [base, reference, target]: cases)
    {
        CAPTURE(base);
        CAPTURE(reference);
            auto const
        t = resolve (uri_t { base }, reference);
        CHECK(t.string () == target);
        CHECK(describe (uri_t { t.string () }) == describe (t));
    }
    // A path starting with "//" without an authority, as the algorithm of
    // section 5.2 gives it: the text reads back with an authority.
        std::tuple <char const*, char const*, char const*> const
    double_slash[] = {
        { "a:/b", "/.//c", "a|-|-|-|//c|-|-" },
        { "a:/b/c", "..//d", "a|-|-|-|//d|-|-" },
        { "a:/b", "x:/.//c", "x|-|-|-|//c|-|-" },
    };
    for (auto const& [base, reference, components]: double_slash)
    {
        CAPTURE(base);
        CAPTURE(reference);
        CHECK(describe (resolve (uri_t { base }, reference)) == components);
    }
        auto const
    e = error_of ([] { resolve (uri_t { rfc_base }, "g h"); });
    REQUIRE(e);
    CHECK(e->position == 1);
}

TEST_CASE("remove_dot_segments")
{
        std::pair <char const*, char const*> const
    cases[] = {
        // Section 5.2.4.
        { "/a/b/c/./../../g", "/a/g" },
        { "mid/content=5/../6", "mid/6" },
        { "", "" },
        { ".", "" },
        { "..", "" },
        { "/.", "/" },
        { "/..", "/" },
        { "../../g", "g" },
        { "/../../g", "/g" },
        { "a//b/../c", "a//c" },
        { "a/b/..", "a/" },
        { "a/b/.", "a/b/" },
        { "a/.b/..c", "a/.b/..c" },
        // Not on '\'.
        { "a\\..\\b", "a\\..\\b" },
    };
    for (auto const& [path, expected]: cases)
    {
        CAPTURE(path);
        CHECK(remove_dot_segments (path) == expected);
    }
}

TEST_CASE("percent_decode")
{
    using namespace std::literals;
    CHECK(percent_decode ("%7e%2f%41") == "~/A");
    CHECK(percent_decode ("%7E%2F%41") == "~/A");
    CHECK(percent_decode ("") == "");
    CHECK(percent_decode ("a%25b") == "a%b");
    CHECK(percent_decode ("%25%32%35") == "%25");
    CHECK(percent_decode ("%C3%a9") == "\xC3\xA9");
    CHECK(percent_decode ("%00%ff") == "\0\xFF"s);
    // A text, and the position of the invalid percent-encoding.
        std::pair <std::string_view, std::size_t> const
    invalid[] = {
        { "%zz", 0 },
        { "%4g", 0 },
        { "%g4", 0 },
        { "ab%", 2 },
        { "ab%4", 2 },
        { "%41%", 3 },
    };
    for (auto const& [text, position]: invalid)
    {
        CAPTURE(text);
            auto const
        e = error_of ([&] { percent_decode (text); });
        REQUIRE(e);
        CHECK(e->position == position);
        CHECK(e->input () == text);
        CHECK(std::string { e->what () }
            == "percent_decode: '%' not followed by two hexadecimal digits");
    }
}

TEST_CASE("normalization")
{
    // A reference, and its normal form.
        std::pair <char const*, char const*> const
    cases[] = {
        { "HTTP:g", "http:g" },
        { "http://ExAmple.COM/", "http://example.com/" },
        { "http://[ABcd::eF]", "http://[abcd::ef]" },
        { "http://Ex%41mple/", "http://example/" },
        // The userinfo keeps its case.
        { "http://U%3a@a", "http://U%3A@a" },
        { "http://a/%7e%7E~", "http://a/~~~" },
        { "http://a/%c3%a9", "http://a/%C3%A9" },
        { "http://a/%2f?%3f#%5b", "http://a/%2F?%3F#%5B" },
        { "http://a/b/%2e%2E/c", "http://a/c" },
        { "http://a/b/./c/../d", "http://a/b/d" },
        { "urn:a/./b/../c", "urn:a/c" },
        { "/a/./b", "/a/b" },
        // A relative path keeps its dot segments.
        { "a/./b", "a/./b" },
        { "../a", "../a" },
        // A path starting with "//" without an authority (section 5.2.4).
        { "a:/.//b", "a://b" },
        { "a:/b/..//c", "a://c" },
        // Not scheme-based.
        { "http://a:/", "http://a:/" },
        { "http://a:80", "http://a:80" },
        { "", "" },
        { "?#", "?#" },
    };
    for (auto const& [reference, expected]: cases)
    {
        CAPTURE(reference);
            auto const
        n = normalize (uri_reference_t { reference });
        CHECK(n.string () == expected);
        CHECK(normalize (n).string () == expected);
    }
        auto const
    n = normalize (uri_t { "HTTP://a/./b" });
    static_assert (std::is_same_v <decltype (n), uri_t const>);
    CHECK(n.string () == "http://a/b");
}

TEST_CASE("equality and hash")
{
    // Groups of equal references; references of different groups differ.
        std::vector <std::vector <char const*>> const
    groups = {
        { "http://a/~", "HTTP://A/%7e", "http://a/%7E", "http://a/b/../~" },
        { "http://a/%2F", "http://a/%2f" },
        { "http://a/" },
        { "http://a/B" },
        { "http://a:80/" },
        { "http://a" },
        { "http://a?" },
        { "http://a#" },
        { "a/../b" },
        { "b" },
    };
        std::hash <uri_reference_t> const
    hash;
    for (std::size_t i = 0; i < groups.size (); ++i)
    {
        for (std::size_t j = 0; j < groups.size (); ++j)
        {
            for (auto const a: groups[i])
            {
                for (auto const b: groups[j])
                {
                    CAPTURE(a);
                    CAPTURE(b);
                        uri_reference_t const
                    x { a }, y { b };
                    CHECK((x == y) == (i == j));
                    CHECK((x != y) == (i != j));
                    if (i == j)
                    {
                        CHECK(hash (x) == hash (y));
                    }
                }
            }
        }
    }
        std::unordered_set <uri_t> const
    set { uri_t { "HTTP://A/%7e" }, uri_t { "http://a/~" } };
    CHECK(set.size () == 1);
    CHECK(uri_t { "a:b" } == uri_reference_t { "A:b" });
}

TEST_CASE("evaluation at compile time")
{
    static_assert (uri_reference_t { "http://a/b?q#f" }.path () == "/b");
    static_assert (
           resolve (uri_t { rfc_base }, "../g").string ()
        == "http://a/b/g"
    );
    static_assert (uri_t { "HTTP://A/%7e" } == uri_t { "http://a/~" });
    static_assert (remove_dot_segments ("/a/b/c/./../../g") == "/a/g");
    static_assert (percent_decode ("%7e") == "~");
}
