#include "common/SourceFile.hpp"
#include "common/SourceLocation.hpp"
#include "framework/TestFramework.hpp"

using bminor::SourceFile;
using bminor::SourceLocation;

TEST_CASE("source", "line text with LF endings") {
    auto source = SourceFile::fromString("a.bminor", "first\nsecond\nthird");
    CHECK_EQ(source->lineCount(), std::size_t{3});
    CHECK_EQ(source->lineText(1), "first");
    CHECK_EQ(source->lineText(2), "second");
    CHECK_EQ(source->lineText(3), "third");
    CHECK_EQ(source->name(), "a.bminor");
}

TEST_CASE("source", "line text with CRLF endings") {
    auto source = SourceFile::fromString("b", "one\r\ntwo\r\n");
    CHECK_EQ(source->lineCount(), std::size_t{3});
    CHECK_EQ(source->lineText(1), "one");
    CHECK_EQ(source->lineText(2), "two");
    CHECK_EQ(source->lineText(3), "");
}

TEST_CASE("source", "line numbers out of range give empty text") {
    auto source = SourceFile::fromString("c", "only");
    CHECK_EQ(source->lineText(0), "");
    CHECK_EQ(source->lineText(2), "");
    CHECK_EQ(source->lineText(-4), "");
}

TEST_CASE("source", "empty file has one empty line") {
    auto source = SourceFile::fromString("d", "");
    CHECK_EQ(source->lineCount(), std::size_t{1});
    CHECK_EQ(source->lineText(1), "");
}

TEST_CASE("source", "missing file reports an error") {
    std::string error;
    auto source = SourceFile::fromPath("no/such/dir/missing.bminor", error);
    CHECK(source == nullptr);
    CHECK_EQ(error, "cannot open file 'no/such/dir/missing.bminor'");
}

TEST_CASE("source", "reading a real file keeps its bytes") {
    std::string error;
    auto source = SourceFile::fromPath("examples/valid/factorial.bminor", error);
    REQUIRE(source != nullptr);
    CHECK(error.empty());
    CHECK_EQ(source->lineText(1), "factorial: function integer ( n: integer ) = {");
    CHECK_EQ(source->name(), "examples/valid/factorial.bminor");
}

TEST_CASE("source", "UTF-8 continuation bytes") {
    CHECK(bminor::isUtf8Continuation(0x80));
    CHECK(bminor::isUtf8Continuation(0xBF));
    CHECK_FALSE(bminor::isUtf8Continuation(0xC3));
    CHECK_FALSE(bminor::isUtf8Continuation('a'));
}

TEST_CASE("source", "location formatting") {
    SourceLocation location;
    CHECK_EQ(location.toString(), "<input>:1:1");
    location.file = std::make_shared<const std::string>("prog.bminor");
    location.line = 12;
    location.column = 7;
    CHECK_EQ(location.lineColumn(), "12:7");
    CHECK_EQ(location.toString(), "prog.bminor:12:7");
}

TEST_CASE("source", "a line and a column give an offset in the text") {
    auto source = SourceFile::fromString("e", "ab\r\n\xC3\xA9x\n");
    CHECK_EQ(source->offsetAt(1, 1).value_or(99), std::size_t{0});
    CHECK_EQ(source->offsetAt(1, 3).value_or(99), std::size_t{2});
    CHECK_EQ(source->offsetAt(2, 1).value_or(99), std::size_t{4});
    CHECK_EQ(source->offsetAt(2, 2).value_or(99), std::size_t{6});
    CHECK_EQ(source->offsetAt(3, 1).value_or(99), std::size_t{8});
}

TEST_CASE("source", "a position outside the text has no offset") {
    auto source = SourceFile::fromString("f", "ab\ncd");
    CHECK_FALSE(source->offsetAt(1, 4).has_value());
    CHECK_FALSE(source->offsetAt(3, 1).has_value());
    CHECK_FALSE(source->offsetAt(0, 1).has_value());
    CHECK_FALSE(source->offsetAt(1, 0).has_value());
    CHECK(source->offsetAt(2, 3).has_value());
}
