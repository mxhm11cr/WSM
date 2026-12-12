#include "wsm/webdav_protocol.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace webdav = wsm::runtime::webdav;

#define CHECK(expr)                                                                                 \
    do {                                                                                            \
        if (!(expr)) {                                                                              \
            std::cerr << "FAIL at line " << __LINE__ << ": " << #expr << "\n";                      \
            return 1;                                                                               \
        }                                                                                           \
    } while (0)

int main() {
    // ---- parse_byte_range (RFC 9110 §14.1.2 & §15.5.17)
    {
        auto r = webdav::parse_byte_range("", 100);
        CHECK(r.status == webdav::ByteRangeStatus::None);

        r = webdav::parse_byte_range("bytes=0-9", 100);
        CHECK(r.status == webdav::ByteRangeStatus::Satisfiable && r.from == 0 && r.to == 9);

        r = webdav::parse_byte_range("BYTES=50-999", 100);
        CHECK(r.status == webdav::ByteRangeStatus::Satisfiable && r.from == 50 && r.to == 99);

        r = webdav::parse_byte_range("bytes=10-", 100);
        CHECK(r.status == webdav::ByteRangeStatus::Satisfiable && r.from == 10 && r.to == 99);

        r = webdav::parse_byte_range("bytes=-10", 100);
        CHECK(r.status == webdav::ByteRangeStatus::Satisfiable && r.from == 90 && r.to == 99);

        r = webdav::parse_byte_range("bytes=-500", 100);
        CHECK(r.status == webdav::ByteRangeStatus::Satisfiable && r.from == 0 && r.to == 99);

        // Unsatisfiable ranges must return Unsatisfiable (416), never underflow.
        CHECK(webdav::parse_byte_range("bytes=100-", 100).status == webdav::ByteRangeStatus::Unsatisfiable);
        CHECK(webdav::parse_byte_range("bytes=999999-", 100).status == webdav::ByteRangeStatus::Unsatisfiable);
        CHECK(webdav::parse_byte_range("bytes=100-200", 100).status == webdav::ByteRangeStatus::Unsatisfiable);
        CHECK(webdav::parse_byte_range("bytes=-0", 100).status == webdav::ByteRangeStatus::Unsatisfiable);
        CHECK(webdav::parse_byte_range("bytes=0-0", 0).status == webdav::ByteRangeStatus::Unsatisfiable);
        CHECK(webdav::parse_byte_range("bytes=-1", 0).status == webdav::ByteRangeStatus::Unsatisfiable);

        // Invalid or unsupported ranges must be ignored (200 OK).
        CHECK(webdav::parse_byte_range("bytes=50-10", 100).status == webdav::ByteRangeStatus::None);
        CHECK(webdav::parse_byte_range("bytes=-5-10", 100).status == webdav::ByteRangeStatus::None);
        CHECK(webdav::parse_byte_range("bytes=0-1, 4-5", 100).status == webdav::ByteRangeStatus::None);
        CHECK(webdav::parse_byte_range("bytes=-", 100).status == webdav::ByteRangeStatus::None);
        CHECK(webdav::parse_byte_range("bytes=abc-def", 100).status == webdav::ByteRangeStatus::None);
        CHECK(webdav::parse_byte_range("bytes=99999999999999999999999-", 100).status == webdav::ByteRangeStatus::None);
        CHECK(webdav::parse_byte_range("items=0-5", 100).status == webdav::ByteRangeStatus::None);
    }

    // ---- parse_chunk_size (RFC 9112 §7.1)
    {
        uint64_t n = 99;
        CHECK(webdav::parse_chunk_size("0", n) && n == 0);
        CHECK(webdav::parse_chunk_size("1F", n) && n == 0x1F);
        CHECK(webdav::parse_chunk_size("deadbeef", n) && n == 0xdeadbeefULL);
        CHECK(webdav::parse_chunk_size("10;ext=val", n) && n == 0x10);
        CHECK(webdav::parse_chunk_size("ff ; foo=bar", n) && n == 0xff);

        CHECK(!webdav::parse_chunk_size("", n));
        CHECK(!webdav::parse_chunk_size("xyz", n));
        CHECK(!webdav::parse_chunk_size("-1", n));
        CHECK(!webdav::parse_chunk_size(" 10", n));
        CHECK(!webdav::parse_chunk_size("0x10", n));
        CHECK(!webdav::parse_chunk_size("10 garbage", n));
        CHECK(!webdav::parse_chunk_size("10000000000000000", n));
    }

    // ---- parse_content_length (RFC 9112 §6.3)
    {
        uint64_t len = 99;
        CHECK(webdav::parse_content_length("", len) && len == 0);
        CHECK(webdav::parse_content_length("   ", len) && len == 0);
        CHECK(webdav::parse_content_length("0", len) && len == 0);
        CHECK(webdav::parse_content_length(" 4096 ", len) && len == 4096);

        CHECK(webdav::parse_content_length("18446744073709551615", len) &&
              len == std::numeric_limits<uint64_t>::max());

        CHECK(!webdav::parse_content_length("-1", len));
        CHECK(!webdav::parse_content_length("12abc", len));
        CHECK(!webdav::parse_content_length("18446744073709551616", len));
    }

    // ---- extract_token_subpath (request target & Destination header)
    {
        std::string sub;
        CHECK(webdav::extract_token_subpath("/tok/C/Users/a%20b.txt?v=1#frag", "tok", sub) &&
              sub == "/C/Users/a b.txt");
        CHECK(webdav::extract_token_subpath("http://127.0.0.1:8080/tok/C/foo?x=1", "tok", sub) &&
              sub == "/C/foo");
        CHECK(webdav::extract_token_subpath("/tok", "tok", sub) && sub.empty());
        CHECK(webdav::extract_token_subpath("/tok/", "tok", sub) && sub == "/");

        // Token boundary must be enforced: "/tokC/foo" must not match token "tok".
        CHECK(!webdav::extract_token_subpath("/tokC/foo", "tok", sub));
        CHECK(!webdav::extract_token_subpath("http://127.0.0.1:8080/tokC/foo", "tok", sub));
        CHECK(!webdav::extract_token_subpath("/tok2/C/foo", "tok", sub));
        CHECK(!webdav::extract_token_subpath("/other/C/foo", "tok", sub));
        CHECK(!webdav::extract_token_subpath("", "tok", sub));
    }

    // ---- classify_path_relation (RFC 4918 §9.8/§9.9 & NTFS semantics)
    {
        using Segs = std::vector<std::string>;
        CHECK(webdav::classify_path_relation(Segs{"C", "Users", "a.txt"}, Segs{"C", "Users", "a.txt"}) ==
              webdav::PathRelation::SameExact);
        CHECK(webdav::classify_path_relation(Segs{"C", "Users", "a.txt"}, Segs{"C", "Users", "A.txt"}) ==
              webdav::PathRelation::SameCaseInsensitive);
        CHECK(webdav::classify_path_relation(Segs{"C", "dir"}, Segs{"C", "DIR", "sub", "file"}) ==
              webdav::PathRelation::DestInsideSource);
        CHECK(webdav::classify_path_relation(Segs{"C", "dir"}, Segs{"C", "dir2"}) ==
              webdav::PathRelation::Disjoint);
        CHECK(webdav::classify_path_relation(Segs{"C", "a.txt"}, Segs{"D", "a.txt"}) ==
              webdav::PathRelation::Disjoint);
    }

    std::cout << "All WebDAV protocol tests passed.\n";
    return 0;
}
