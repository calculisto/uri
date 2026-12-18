// Parsing, resolution and normalization of URI references, as in RFC 3986
// (section numbers in brackets).
#pragma once
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

    namespace
calculisto::uri
{
// Thrown where a text isn't a URI reference, or isn't a URI where one is
// required, and where a percent-encoding is invalid. The message names the
// function and the condition (e.g. "uri_t: not a URI (no scheme)"). Like
// the standard exceptions, it is copied without throwing: the input is
// shared by the copies.
    struct
syntax_error_e
    : std::invalid_argument
{
    syntax_error_e (
          char const*      function
        , char const*      condition
        , std::string_view text
        , std::size_t      offset
    )
        : std::invalid_argument {
              std::string { function } + ": " + condition
          }
        , position { offset }
        , input_m { std::make_shared <std::string const> (text) }
    {}

    // The text that can't be parsed.
        std::string const&
    input () const noexcept
    {
        return *input_m;
    }

    // The offset in input () of the first character that can't be parsed.
        std::size_t
    position;

private:
        std::shared_ptr <std::string const>
    input_m;
};

// [3.2] authority = [ userinfo "@" ] host [ ":" port ]. The host is apart
// from the userinfo because normalization lowercases it.
    struct
authority_t
{
        std::optional <std::string>
    userinfo;
        std::string
    host;
    // Digits only, possibly empty ("http://a:/" has an empty port).
        std::optional <std::string>
    port;

        friend constexpr bool
    operator == (authority_t const&, authority_t const&) = default;
};

    namespace
detail
{
    // The components of a URI reference. An absent component differs from
    // an empty one [5.3].
        struct
    components_t
    {
            std::optional <std::string>
        scheme;
            std::optional <authority_t>
        authority;
            std::string
        path;
            std::optional <std::string>
        query;
            std::optional <std::string>
        fragment;

            friend constexpr bool
        operator == (components_t const&, components_t const&) = default;
    };

    // [2] Character classes.
        constexpr bool
    is_alpha (char c) noexcept
    {
        return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z');
    }
        constexpr bool
    is_digit (char c) noexcept
    {
        return c >= '0' and c <= '9';
    }
        constexpr bool
    is_hexdig (char c) noexcept
    {
        return
               is_digit (c)
            or (c >= 'a' and c <= 'f')
            or (c >= 'A' and c <= 'F');
    }
        constexpr bool
    is_unreserved (char c) noexcept
    {
        return
               is_alpha (c)
            or is_digit (c)
            or c == '-'
            or c == '.'
            or c == '_'
            or c == '~';
    }
        constexpr bool
    is_sub_delim (char c) noexcept
    {
        return std::string_view { "!$&'()*+,;=" }.find (c)
            != std::string_view::npos;
    }
        constexpr bool
    is_pchar (char c) noexcept
    {
        return is_unreserved (c) or is_sub_delim (c) or c == ':' or c == '@';
    }

    // The offset in text of the first character of [begin, end) that is
    // neither part of a percent-encoding nor accepted by allowed, or npos.
        template <class Allowed>
        constexpr std::size_t
    first_invalid (
          std::string_view text
        , std::size_t      begin
        , std::size_t      end
        , Allowed          allowed
    ) noexcept
    {
        for (auto i = begin; i < end; ++i)
        {
            if (text[i] == '%')
            {
                if (
                        i + 2 >= end
                     or not is_hexdig (text[i + 1])
                     or not is_hexdig (text[i + 2])
                ){
                    return i;
                }
                i += 2;
            }
            else if (not allowed (text[i]))
            {
                return i;
            }
        }
        return std::string_view::npos;
    }

    // [3.2.2] dec-octet: at most 255, without leading zeros.
        constexpr bool
    is_dec_octet (std::string_view s) noexcept
    {
        if (s.empty () or s.size () > 3 or (s.size () > 1 and s[0] == '0'))
        {
            return false;
        }
            int
        value = 0;
        for (char c: s)
        {
            if (not is_digit (c))
            {
                return false;
            }
            value = value * 10 + (c - '0');
        }
        return value <= 255;
    }
        constexpr bool
    is_ipv4_address (std::string_view s) noexcept
    {
        for (int k = 0; k < 3; ++k)
        {
                auto const
            dot = s.find ('.');
            if (
                    dot == std::string_view::npos
                 or not is_dec_octet (s.substr (0, dot))
            ){
                return false;
            }
            s.remove_prefix (dot + 1);
        }
        return is_dec_octet (s);
    }
    // h16 = 1*4HEXDIG
        constexpr bool
    is_h16 (std::string_view s) noexcept
    {
        if (s.empty () or s.size () > 4)
        {
            return false;
        }
        for (char c: s)
        {
            if (not is_hexdig (c))
            {
                return false;
            }
        }
        return true;
    }
    // The number of 16-bit pieces of a part of an IPv6 address without
    // "::" (an IPv4 address counts 2), or -1 if it is invalid.
        constexpr int
    ipv6_pieces (std::string_view part, bool may_end_with_ipv4) noexcept
    {
        if (part.empty ())
        {
            return 0;
        }
            int
        pieces = 0;
        while (true)
        {
                auto const
            colon = part.find (':');
                auto const
            piece = part.substr (0, colon);
            if (colon == std::string_view::npos)
            {
                if (is_h16 (piece))
                {
                    return pieces + 1;
                }
                if (may_end_with_ipv4 and is_ipv4_address (piece))
                {
                    return pieces + 2;
                }
                return -1;
            }
            if (not is_h16 (piece))
            {
                return -1;
            }
            ++pieces;
            part.remove_prefix (colon + 1);
            // A single ':' at the end.
            if (part.empty ())
            {
                return -1;
            }
        }
    }
    // [3.2.2] IPv6address: 8 pieces, the last two possibly an IPv4 address,
    // or fewer with one "::" standing for at least one piece.
        constexpr bool
    is_ipv6_address (std::string_view s) noexcept
    {
            auto const
        double_colon = s.find ("::");
        if (double_colon == std::string_view::npos)
        {
            return ipv6_pieces (s, true) == 8;
        }
        if (s.find ("::", double_colon + 1) != std::string_view::npos)
        {
            return false;
        }
            auto const
        before = ipv6_pieces (s.substr (0, double_colon), false);
            auto const
        after = ipv6_pieces (s.substr (double_colon + 2), true);
        return before >= 0 and after >= 0 and before + after <= 7;
    }
    // [3.2.2] IPvFuture = "v" 1*HEXDIG "." 1*( unreserved / sub-delims / ":" )
        constexpr bool
    is_ipv_future (std::string_view s) noexcept
    {
        if (s.size () < 4 or (s[0] != 'v' and s[0] != 'V'))
        {
            return false;
        }
            auto const
        dot = s.find ('.');
        if (dot == std::string_view::npos or dot == 1 or dot + 1 == s.size ())
        {
            return false;
        }
        for (auto i = std::size_t { 1 }; i < dot; ++i)
        {
            if (not is_hexdig (s[i]))
            {
                return false;
            }
        }
        for (auto i = dot + 1; i < s.size (); ++i)
        {
            if (
                    not is_unreserved (s[i])
                and not is_sub_delim (s[i])
                and s[i] != ':'
            ){
                return false;
            }
        }
        return true;
    }

    // [4.1] Parses a URI-reference: splits it as in Appendix B, then checks
    // each component against its rule of Appendix A. The split is
    // unambiguous for a valid reference, as no component contains the
    // delimiter that ends it. Throws syntax_error_e, naming function.
        constexpr components_t
    parse (std::string_view text, char const* function)
    {
            constexpr auto
        npos = std::string_view::npos;
            components_t
        c;
        auto fail = [&] (std::size_t position, char const* condition)
        {
            throw syntax_error_e { function, condition, text, position };
        };
        auto check = [&] (
              std::size_t begin
            , std::size_t end
            , auto        allowed
            , char const* condition
        ){
                auto const
            invalid = first_invalid (text, begin, end, allowed);
            if (invalid != npos)
            {
                fail (invalid, condition);
            }
        };
            auto const
        size = text.size ();
            std::size_t
        i = 0;

        // scheme = ALPHA *( ALPHA / DIGIT / "+" / "-" / "." )
            auto const
        scheme_end = text.find_first_of (":/?#");
        if (scheme_end != npos and scheme_end > 0 and text[scheme_end] == ':')
        {
            if (not is_alpha (text[0]))
            {
                fail (0, "a scheme starts with a letter");
            }
            for (auto k = std::size_t { 1 }; k < scheme_end; ++k)
            {
                if (
                        not is_alpha (text[k])
                    and not is_digit (text[k])
                    and text[k] != '+'
                    and text[k] != '-'
                    and text[k] != '.'
                ){
                    fail (k, "invalid character in the scheme");
                }
            }
            c.scheme = std::string { text.substr (0, scheme_end) };
            i = scheme_end + 1;
        }

        // "//" authority
        if (text.substr (i, 2) == "//")
        {
                auto const
            begin = i + 2;
                auto
            end = text.find_first_of ("/?#", begin);
            if (end == npos)
            {
                end = size;
            }
                authority_t
            authority;
                auto
            host_begin = begin;
                auto const
            at = text.find ('@', begin);
            if (at < end)
            {
                check (
                      begin
                    , at
                    , [] (char x) {
                          return
                                 is_unreserved (x)
                              or is_sub_delim (x)
                              or x == ':';
                      }
                    , "invalid character in the userinfo"
                );
                authority.userinfo = std::string {
                    text.substr (begin, at - begin)
                };
                host_begin = at + 1;
            }
                auto
            host_end = end;
            if (host_begin < end and text[host_begin] == '[')
            {
                    auto const
                close = text.find (']', host_begin);
                if (close >= end)
                {
                    fail (host_begin, "'[' without ']'");
                }
                    auto const
                literal = text.substr (host_begin + 1, close - host_begin - 1);
                if (
                        not is_ipv6_address (literal)
                    and not is_ipv_future (literal)
                ){
                    fail (host_begin, "invalid IP literal");
                }
                host_end = close + 1;
                if (host_end < end and text[host_end] != ':')
                {
                    fail (host_end, "invalid character after ']'");
                }
            }
            else
            {
                    auto const
                colon = text.find (':', host_begin);
                if (colon < end)
                {
                    host_end = colon;
                }
                // An IPv4 address is also a reg-name.
                check (
                      host_begin
                    , host_end
                    , [] (char x) {
                          return is_unreserved (x) or is_sub_delim (x);
                      }
                    , "invalid character in the host"
                );
            }
            authority.host = std::string {
                text.substr (host_begin, host_end - host_begin)
            };
            if (host_end < end)
            {
                for (auto k = host_end + 1; k < end; ++k)
                {
                    if (not is_digit (text[k]))
                    {
                        fail (k, "invalid character in the port");
                    }
                }
                authority.port = std::string {
                    text.substr (host_end + 1, end - host_end - 1)
                };
            }
            c.authority = std::move (authority);
            i = end;
        }

        // path
            auto
        path_end = text.find_first_of ("?#", i);
        if (path_end == npos)
        {
            path_end = size;
        }
        check (
              i
            , path_end
            , [] (char x) { return is_pchar (x) or x == '/'; }
            , "invalid character in the path"
        );
        // [4.2] path-noscheme: no ':' in the first segment of a relative
        // path. The split ensures it, except for a ':' in first position
        // (an empty scheme).
        if (not c.scheme and not c.authority)
        {
                auto const
            first = text.find_first_of (":/", i);
            if (first < path_end and text[first] == ':')
            {
                fail (first, "':' in the first segment of a relative path");
            }
        }
        c.path = std::string { text.substr (i, path_end - i) };
        i = path_end;

        // "?" query, "#" fragment
        auto query_or_fragment = [] (char x)
        {
            return is_pchar (x) or x == '/' or x == '?';
        };
        if (i < size and text[i] == '?')
        {
                auto
            end = text.find ('#', i);
            if (end == npos)
            {
                end = size;
            }
            check (
                  i + 1
                , end
                , query_or_fragment
                , "invalid character in the query"
            );
            c.query = std::string { text.substr (i + 1, end - i - 1) };
            i = end;
        }
        if (i < size and text[i] == '#')
        {
            check (
                  i + 1
                , size
                , query_or_fragment
                , "invalid character in the fragment"
            );
            c.fragment = std::string { text.substr (i + 1) };
        }
        return c;
    }

    // [5.3] Component recomposition.
        constexpr std::string
    recompose (components_t const& c)
    {
            std::string
        result;
        if (c.scheme)
        {
            result += *c.scheme;
            result += ':';
        }
        if (c.authority)
        {
            result += "//";
            if (c.authority->userinfo)
            {
                result += *c.authority->userinfo;
                result += '@';
            }
            result += c.authority->host;
            if (c.authority->port)
            {
                result += ':';
                result += *c.authority->port;
            }
        }
        result += c.path;
        if (c.query)
        {
            result += '?';
            result += *c.query;
        }
        if (c.fragment)
        {
            result += '#';
            result += *c.fragment;
        }
        return result;
    }

    // The value of a hexadecimal digit.
        constexpr int
    hex_value (char c) noexcept
    {
        if (is_digit (c))
        {
            return c - '0';
        }
        if (c >= 'a' and c <= 'f')
        {
            return c - 'a' + 10;
        }
        return c - 'A' + 10;
    }
        constexpr char
    to_lower (char c) noexcept
    {
        return c >= 'A' and c <= 'Z' ? static_cast <char> (c - 'A' + 'a') : c;
    }
        constexpr char
    to_upper (char c) noexcept
    {
        return c >= 'a' and c <= 'z' ? static_cast <char> (c - 'a' + 'A') : c;
    }

    // [6.2.2.1, 6.2.2.2] Decodes the percent-encodings of unreserved
    // characters, writes the others in upper case, and, if lower, the
    // characters outside the percent-encodings in lower case. The text is
    // valid: a '%' is followed by two hexadecimal digits.
        constexpr std::string
    normalize_component (std::string_view text, bool lower)
    {
            std::string
        result;
        result.reserve (text.size ());
        for (auto i = std::size_t { 0 }; i < text.size (); ++i)
        {
            if (text[i] != '%')
            {
                result += lower ? to_lower (text[i]) : text[i];
                continue;
            }
                auto const
            decoded = static_cast <char> (
                  hex_value (text[i + 1]) * 16 + hex_value (text[i + 2])
            );
            if (is_unreserved (decoded))
            {
                result += lower ? to_lower (decoded) : decoded;
            }
            else
            {
                result += '%';
                result += to_upper (text[i + 1]);
                result += to_upper (text[i + 2]);
            }
            i += 2;
        }
        return result;
    }

    // Gives access to the constructors from components.
    struct access_t;
} // namespace detail

// [5.2.4] Removes the segments "." and ".." from a path. Not on '\'.
    constexpr std::string
remove_dot_segments (std::string_view path)
{
        std::string
    output;
        auto
    input = path;
    auto remove_last_segment = [&]
    {
            auto const
        slash = output.rfind ('/');
        output.erase (slash == std::string::npos ? 0 : slash);
    };
    while (not input.empty ())
    {
        // A
        if (input.starts_with ("../"))
        {
            input.remove_prefix (3);
        }
        else if (input.starts_with ("./"))
        {
            input.remove_prefix (2);
        }
        // B
        else if (input.starts_with ("/./"))
        {
            input.remove_prefix (2);
        }
        else if (input == "/.")
        {
            input = "/";
        }
        // C
        else if (input.starts_with ("/../"))
        {
            input.remove_prefix (3);
            remove_last_segment ();
        }
        else if (input == "/..")
        {
            input = "/";
            remove_last_segment ();
        }
        // D
        else if (input == "." or input == "..")
        {
            input = {};
        }
        // E
        else
        {
                auto const
            end = input.find ('/', 1);
            output += input.substr (0, end);
            input.remove_prefix (end == std::string_view::npos
                ? input.size ()
                : end
            );
        }
    }
    return output;
}

// [2.1] Decodes the percent-encodings, in upper or lower case. Throws
// syntax_error_e where a '%' isn't followed by two hexadecimal digits. The
// result is bytes, not checked as UTF-8.
    constexpr std::string
percent_decode (std::string_view text)
{
        std::string
    result;
    result.reserve (text.size ());
    for (auto i = std::size_t { 0 }; i < text.size (); ++i)
    {
        if (text[i] != '%')
        {
            result += text[i];
            continue;
        }
        if (
                i + 2 >= text.size ()
             or not detail::is_hexdig (text[i + 1])
             or not detail::is_hexdig (text[i + 2])
        ){
            throw syntax_error_e {
                  "percent_decode"
                , "'%' not followed by two hexadecimal digits"
                , text
                , i
            };
        }
        result += static_cast <char> (
              detail::hex_value (text[i + 1]) * 16
            + detail::hex_value (text[i + 2])
        );
        i += 2;
    }
    return result;
}

// [4.1] A URI reference: a URI or a relative reference. It is made only by
// parsing a text, or by the functions of this header, so its components
// follow the grammar, with one exception that RFC 3986's algorithms create:
// removing dot segments may leave a path starting with "//" without an
// authority (resolving "/.//c" against "a:/b" gives the path "//c"). The
// text of such a reference ("a://c") reads back as another one, with an
// authority. An absent component differs from an empty one: "a?" has an
// empty query, "a" none [5.3].
    class
uri_reference_t
{
public:
    // Throws syntax_error_e. Explicit, as it may throw.
        constexpr explicit
    uri_reference_t (std::string_view text)
        : components_m { detail::parse (text, "uri_reference_t") }
    {}

        constexpr std::optional <std::string> const&
    scheme () const noexcept
    {
        return components_m.scheme;
    }
        constexpr std::optional <authority_t> const&
    authority () const noexcept
    {
        return components_m.authority;
    }
    // Always present, possibly empty [3.3].
        constexpr std::string const&
    path () const noexcept
    {
        return components_m.path;
    }
        constexpr std::optional <std::string> const&
    query () const noexcept
    {
        return components_m.query;
    }
        constexpr std::optional <std::string> const&
    fragment () const noexcept
    {
        return components_m.fragment;
    }

    // [5.3] The text, recomposed: the text parsed, character for character.
        constexpr std::string
    string () const
    {
        return detail::recompose (components_m);
    }

    // A copy without the fragment.
        constexpr uri_reference_t
    without_fragment () const
    {
            auto
        result = *this;
        result.components_m.fragment.reset ();
        return result;
    }

    // Of the normalized forms (see normalize): "HTTP://a/%7e" equals
    // "http://a/~".
        friend constexpr bool
    operator == (uri_reference_t const& a, uri_reference_t const& b);

private:
    friend class uri_t;
    friend struct detail::access_t;

        constexpr explicit
    uri_reference_t (detail::components_t components)
        : components_m { std::move (components) }
    {}

        detail::components_t
    components_m;
};

// [3] A URI: a reference with a scheme. It may have a fragment; the base of
// a resolution is a URI, whose fragment is ignored [5.1].
    class
uri_t
    : public uri_reference_t
{
public:
    // Throws syntax_error_e, also for a relative reference.
        constexpr explicit
    uri_t (std::string_view text)
        : uri_t { uri_reference_t { detail::parse (text, "uri_t") }, "uri_t" }
    {}
    // Throws syntax_error_e if the reference has no scheme.
        constexpr explicit
    uri_t (uri_reference_t reference)
        : uri_t { std::move (reference), "uri_t" }
    {}

        constexpr std::string const&
    scheme () const noexcept
    {
        return *uri_reference_t::scheme ();
    }

        constexpr uri_t
    without_fragment () const
    {
        return uri_t { uri_reference_t::without_fragment () };
    }

private:
        constexpr
    uri_t (uri_reference_t reference, char const* function)
        : uri_reference_t { std::move (reference) }
    {
        if (not uri_reference_t::scheme ())
        {
            throw syntax_error_e {
                  function
                , "not a URI (no scheme)"
                , string ()
                , 0
            };
        }
    }
};

    namespace
detail
{
        struct
    access_t
    {
            static constexpr components_t const&
        components (uri_reference_t const& reference) noexcept
        {
            return reference.components_m;
        }
            static constexpr uri_reference_t
        make (components_t components)
        {
            return uri_reference_t { std::move (components) };
        }
    };

    // [6.2.2] See normalize.
        constexpr components_t
    normalize (components_t c)
    {
        if (c.scheme)
        {
            for (char& x: *c.scheme)
            {
                x = to_lower (x);
            }
        }
        if (c.authority)
        {
                auto&
            a = *c.authority;
            if (a.userinfo)
            {
                a.userinfo = normalize_component (*a.userinfo, false);
            }
            a.host = normalize_component (a.host, true);
        }
        c.path = normalize_component (c.path, false);
        if (c.scheme or c.path.starts_with ('/'))
        {
            c.path = remove_dot_segments (c.path);
        }
        if (c.query)
        {
            c.query = normalize_component (*c.query, false);
        }
        if (c.fragment)
        {
            c.fragment = normalize_component (*c.fragment, false);
        }
        return c;
    }

    // [5.2.3] Merges a relative path with the path of the base.
        constexpr std::string
    merge (components_t const& base, std::string const& path)
    {
        if (base.authority and base.path.empty ())
        {
            return "/" + path;
        }
            auto const
        slash = base.path.rfind ('/');
        if (slash == std::string::npos)
        {
            return path;
        }
        return base.path.substr (0, slash + 1) + path;
    }
} // namespace detail

    constexpr bool
operator == (uri_reference_t const& a, uri_reference_t const& b)
{
    return
           detail::normalize (detail::access_t::components (a))
        == detail::normalize (detail::access_t::components (b));
}

// [6.2.2] Syntax-based normalization: the scheme and the host in lower case
// [6.2.2.1]; the percent-encodings in upper case, those of unreserved
// characters decoded [6.2.2.2]; the dot segments removed from the path of a
// URI and from an absolute path [6.2.2.3], which may leave a path starting
// with "//" without an authority (see uri_reference_t). Not scheme-based
// [6.2.3]: "http://a:80/" and "http://a/" differ.
    constexpr uri_reference_t
normalize (uri_reference_t const& reference)
{
    return detail::access_t::make (
          detail::normalize (detail::access_t::components (reference))
    );
}
    constexpr uri_t
normalize (uri_t const& uri)
{
    return uri_t { calculisto::uri::normalize (
          static_cast <uri_reference_t const&> (uri)
    ) };
}

// [5.2.2] The target of a reference, against a base URI. Strict: a
// reference with the scheme of the base ("http:g") isn't taken as relative.
// The path of the result may start with "//" without an authority (see
// uri_reference_t).
    constexpr uri_t
resolve (uri_t const& base, uri_reference_t const& reference)
{
        auto const&
    b = detail::access_t::components (base);
        auto const&
    r = detail::access_t::components (reference);
        detail::components_t
    t;
    if (r.scheme)
    {
        t.scheme = r.scheme;
        t.authority = r.authority;
        t.path = remove_dot_segments (r.path);
        t.query = r.query;
    }
    else
    {
        if (r.authority)
        {
            t.authority = r.authority;
            t.path = remove_dot_segments (r.path);
            t.query = r.query;
        }
        else
        {
            if (r.path.empty ())
            {
                t.path = b.path;
                t.query = r.query ? r.query : b.query;
            }
            else
            {
                if (r.path.starts_with ('/'))
                {
                    t.path = remove_dot_segments (r.path);
                }
                else
                {
                    t.path = remove_dot_segments (detail::merge (b, r.path));
                }
                t.query = r.query;
            }
            t.authority = b.authority;
        }
        t.scheme = b.scheme;
    }
    t.fragment = r.fragment;
    return uri_t { detail::access_t::make (std::move (t)) };
}
// The same, parsing the reference (throws syntax_error_e).
    constexpr uri_t
resolve (uri_t const& base, std::string_view reference)
{
    return calculisto::uri::resolve (base, uri_reference_t { reference });
}
} // namespace calculisto::uri

// Consistent with ==: the hash of the normalized text.
    template <>
    struct
std::hash <calculisto::uri::uri_reference_t>
{
        std::size_t
    operator () (calculisto::uri::uri_reference_t const& reference) const
    {
        return std::hash <std::string> {} (
            calculisto::uri::normalize (reference).string ()
        );
    }
};
    template <>
    struct
std::hash <calculisto::uri::uri_t>
    : std::hash <calculisto::uri::uri_reference_t>
{};
