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

TEST_CASE("types", "same type for equal types") {
    CHECK(sameType(*integerType(), *integerType()));
    CHECK(sameType(*stringType(), *stringType()));
    CHECK(sameType(*arrayType(integerType(), 5), *arrayType(integerType(), 5)));
    CHECK(sameType(*functionType(integerType(), {integerType(), charType()}),
                   *functionType(integerType(), {integerType(), charType()})));
}

TEST_CASE("types", "array size does not matter for the type") {
    CHECK(sameType(*arrayType(integerType(), 5), *arrayType(integerType(), std::nullopt)));
    CHECK(sameType(*arrayType(integerType(), 5), *arrayType(integerType(), 10)));
    CHECK(sameType(*arrayType(arrayType(charType(), 2), 3), *arrayType(arrayType(charType(), 7), 1)));
}

TEST_CASE("types", "different types are not the same") {
    CHECK_FALSE(sameType(*integerType(), *booleanType()));
    CHECK_FALSE(sameType(*charType(), *stringType()));
    CHECK_FALSE(sameType(*integerType(), *arrayType(integerType(), 1)));
    CHECK_FALSE(sameType(*arrayType(integerType(), 5), *arrayType(charType(), 5)));
    CHECK_FALSE(sameType(*arrayType(arrayType(charType(), 2), 3), *arrayType(charType(), 3)));
    CHECK_FALSE(sameType(*functionType(integerType(), {integerType()}), *functionType(integerType(), {})));
    CHECK_FALSE(sameType(*functionType(integerType(), {integerType()}), *functionType(voidType(), {integerType()})));
    CHECK_FALSE(sameType(*functionType(voidType(), {charType()}), *functionType(voidType(), {stringType()})));
    CHECK_FALSE(sameType(*functionType(integerType(), {}), *integerType()));
}

TEST_CASE("types", "the error type is only the same as itself") {
    CHECK(sameType(*errorType(), *errorType()));
    CHECK_FALSE(sameType(*errorType(), *integerType()));
    CHECK_FALSE(sameType(*integerType(), *errorType()));
}

TEST_CASE("types", "the error type is compatible with every type") {
    CHECK(compatible(*errorType(), *integerType()));
    CHECK(compatible(*integerType(), *errorType()));
    CHECK(compatible(*errorType(), *arrayType(charType(), 2)));
    CHECK(compatible(*errorType(), *errorType()));
    CHECK(compatible(*integerType(), *integerType()));
    CHECK_FALSE(compatible(*integerType(), *booleanType()));
    CHECK_FALSE(compatible(*arrayType(integerType(), 2), *arrayType(booleanType(), 2)));
}
