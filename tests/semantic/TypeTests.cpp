#include "framework/TestFramework.hpp"
#include "semantic/Type.hpp"

using namespace bminor;

TEST_CASE("types", "atomic and void types print their names") {
    CHECK_EQ(typeName(*integerType()), "integer");
    CHECK_EQ(typeName(*booleanType()), "boolean");
    CHECK_EQ(typeName(*charType()), "char");
    CHECK_EQ(typeName(*stringType()), "string");
    CHECK_EQ(typeName(*voidType()), "void");
    CHECK_EQ(typeName(*errorType()), "<error>");
}

TEST_CASE("types", "array types print their size and element type") {
    CHECK_EQ(typeName(*arrayType(integerType(), 5)), "array [5] integer");
    CHECK_EQ(typeName(*arrayType(booleanType(), std::nullopt)), "array [] boolean");
    CHECK_EQ(typeName(*arrayType(arrayType(charType(), 3), 2)), "array [2] array [3] char");
}

TEST_CASE("types", "function types print like the scope table in the spec") {
    CHECK_EQ(typeName(*functionType(integerType(), {integerType()})), "(integer) -> integer");
    CHECK_EQ(typeName(*functionType(voidType(), {})), "() -> void");
    CHECK_EQ(typeName(*functionType(booleanType(), {integerType(), arrayType(charType(), std::nullopt)})),
             "(integer, array [] char) -> boolean");
}

TEST_CASE("types", "missing parts become the error type") {
    CHECK_EQ(typeName(*arrayType(nullptr, 2)), "array [2] <error>");
    CHECK_EQ(typeName(*functionType(nullptr, {nullptr})), "(<error>) -> <error>");
}

TEST_CASE("types", "atomic types are the four value types") {
    CHECK(integerType()->isAtomic());
    CHECK(booleanType()->isAtomic());
    CHECK(charType()->isAtomic());
    CHECK(stringType()->isAtomic());
    CHECK_FALSE(voidType()->isAtomic());
    CHECK_FALSE(arrayType(integerType(), 3)->isAtomic());
    CHECK_FALSE(functionType(voidType(), {})->isAtomic());
    CHECK_FALSE(errorType()->isAtomic());
}

TEST_CASE("types", "kind checks") {
    CHECK(errorType()->isError());
    CHECK(voidType()->isVoid());
    CHECK(arrayType(integerType(), 1)->isArray());
    CHECK(functionType(voidType(), {})->isFunction());
    CHECK_FALSE(integerType()->isError());
    CHECK_FALSE(integerType()->isArray());
}

TEST_CASE("types", "simple types are shared") {
    CHECK(integerType() == integerType());
    CHECK(errorType() == errorType());
}
