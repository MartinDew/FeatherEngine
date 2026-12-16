#include <gtest/gtest.h>

import std;
import feather.test_types;

using namespace feather;

namespace {

struct Subject {
	int total = 0;
	void add(int v) { total += v; }
	int get_total() const { return total; }
	int sum3(int a, int b, int c) { return a + b + c + total; }
	int none() { return total + 1; }
	int noexcept_method(int v) noexcept { return v; }
	int const_noexcept(int v) const noexcept { return v; }
	static int twice(int v) { return v * 2; }
	std::string defaults_target(int, const std::string&, double) { return {}; }
	static std::string static_defaults(bool, const std::vector<int>&, float) { return {}; }
};

[[maybe_unused]] int free_function(int a, double b) {
	return a + static_cast<int>(b);
}

} // namespace

TEST(Framework_Functions, BindMethodWithZeroToThreeArguments) {
	Subject subject;
	EXPECT_EQ(bind_method(&Subject::none, &subject)(), 1);
	bind_method(&Subject::add, &subject)(5);
	EXPECT_EQ(subject.total, 5);
	EXPECT_EQ(bind_method(&Subject::sum3, &subject)(1, 2, 3), 11);
}

TEST(Framework_Functions, VisitorPicksTheMatchingOverload) {
	Visitor visitor { [](int) { return 1; }, [](const std::string&) { return 2; } };
	EXPECT_EQ(std::visit(visitor, std::variant<int, std::string> { 3 }), 1);
	EXPECT_EQ(std::visit(visitor, std::variant<int, std::string> { std::string("s") }), 2);
}

TEST(Framework_Functions, FunctionTraitsOfMemberFunctions) {
	using Add = function_traits<decltype(&Subject::add)>;
	static_assert(std::is_same_v<Add::ret, void>);
	static_assert(std::is_same_v<Add::args, std::tuple<int>>);

	using Get = function_traits<decltype(&Subject::get_total)>;
	static_assert(std::is_same_v<Get::ret, int>);
	static_assert(std::is_same_v<Get::args, std::tuple<>>);

	using Sum = function_traits<decltype(&Subject::sum3)>;
	static_assert(std::is_same_v<Sum::args, std::tuple<int, int, int>>);

	using NoExcept = function_traits<decltype(&Subject::noexcept_method)>;
	static_assert(std::is_same_v<NoExcept::ret, int>);
	using ConstNoExcept = function_traits<decltype(&Subject::const_noexcept)>;
	static_assert(std::is_same_v<ConstNoExcept::args, std::tuple<int>>);
	SUCCEED();
}

TEST(Framework_Functions, FunctionTraitsOfStaticAndFreeFunctions) {
	using Twice = function_traits<decltype(&Subject::twice)>;
	static_assert(std::is_same_v<Twice::ret, int>);
	static_assert(std::is_same_v<Twice::args, std::tuple<int>>);
	using Free = function_traits<decltype(&free_function)>;
	static_assert(std::is_same_v<Free::args, std::tuple<int, double>>);
	SUCCEED();
}

TEST(Framework_Functions, FunctionTraitsKeepReferenceParameters) {
	using Target = function_traits<decltype(&Subject::defaults_target)>;
	static_assert(std::is_same_v<Target::args, std::tuple<int, const std::string&, double>>);
	SUCCEED();
}

TEST(Framework_Ftype, DefaultArgsAreTheDecayedTail) {
	static_assert(std::is_same_v<default_args_t<&Subject::defaults_target, 1>, std::tuple<double>>);
	static_assert(std::is_same_v<default_args_t<&Subject::defaults_target, 2>, std::tuple<std::string, double>>);
	static_assert(std::is_same_v<default_args_t<&Subject::defaults_target, 3>, std::tuple<int, std::string, double>>);
	static_assert(std::is_same_v<default_args_t<&Subject::defaults_target, 0>, std::tuple<>>);
	static_assert(std::is_same_v<default_args_t<&Subject::static_defaults, 2>, std::tuple<std::vector<int>, float>>);
	SUCCEED();
}

TEST(Framework_Ftype, MethodDescDefaultsToStrictWithoutDefaults) {
	using Desc = MethodDesc<&Subject::add>;
	static_assert(Desc::strict);
	static_assert(Desc::defaults == nullptr);
	static_assert(Desc::function == &Subject::add);
	const Desc desc { "add"_ss };
	EXPECT_EQ(desc.name, "add"_ss);
	EXPECT_EQ(desc.access, AccessLevel::Public);
}

TEST(Framework_Ftype, PropertyDescExposesAccessors) {
	using Desc = PropertyDesc<&Subject::get_total, nullptr>;
	static_assert(Desc::getter == &Subject::get_total);
	static_assert(Desc::setter == nullptr);
	const Desc desc { "total"_ss };
	EXPECT_EQ(desc.getter_access, AccessLevel::Public);
	EXPECT_EQ(desc.setter_access, AccessLevel::Public);
}
