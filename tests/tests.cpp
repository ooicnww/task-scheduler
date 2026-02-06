#include <gtest/gtest.h>
#include "scheduler.h"
#include <cmath>
#include <string>

float square(float x) { return x * x; }
int sum(int a, int b) { return a + b; }
float negate(float x) { return -x; }
int one() { return 1; }
float pi() { return 3.14f; }
std::string greet(std::string s) { return "Hello " + s; }

struct Adder {
    float base;
    float add(float x) const { return base + x; }
};

TEST(TaskScenario, Task0_NoArgsFunction) {
    TTaskScheduler s;
    auto id = s.add(one);
    EXPECT_EQ(s.getResult<int>(id), 1);
}

TEST(TaskScenario, Task0_FloatReturn) {
    TTaskScheduler s;
    auto id = s.add(pi);
    EXPECT_FLOAT_EQ(s.getResult<float>(id), 3.14f);
}

TEST(TaskScenario, Task1_WithValue) {
    TTaskScheduler s;
    auto id = s.add(square, 5.0f);
    EXPECT_FLOAT_EQ(s.getResult<float>(id), 25.0f);
}


TEST(TaskScenario, Task2_WithValues) {
    TTaskScheduler s;
    auto id = s.add(sum, 3, 7);
    EXPECT_EQ(s.getResult<int>(id), 10);
}

TEST(TaskScenario, Task2_WithOneFuture) {
    TTaskScheduler s;
    auto a = s.add(one);
    auto id = s.add(sum, s.getFutureResult<int>(a), 9);
    EXPECT_EQ(s.getResult<int>(id), 10);
}


TEST(TaskScenario, MethodPointer_WithValue) {
    TTaskScheduler s;
    Adder adder{3.5f};
    auto id = s.add(&Adder::add, adder, 2.5f);
    EXPECT_FLOAT_EQ(s.getResult<float>(id), 6.0f);
}



TEST(TaskScenario, Task2_BothFutures) {
    TTaskScheduler s;
    auto x = s.add([] { return 4; });
    auto y = s.add(one);
    auto id = s.add(sum,
                    s.getFutureResult<int>(x),
                    s.getFutureResult<int>(y));
    EXPECT_EQ(s.getResult<int>(id), 5);
}


TEST(TaskScenario, MethodPointer_WithFuture) {
    TTaskScheduler s;
    Adder ad{10.0f};
    auto base = s.add([] { return 2.5f; });
    auto id = s.add(&Adder::add, ad, s.getFutureResult<float>(base));
    EXPECT_FLOAT_EQ(s.getResult<float>(id), 12.5f);
}


TEST(TaskScenario, DeepDependencyChain) {
    TTaskScheduler s;
    auto id = s.add(one);
    for (int i = 0; i < 10; ++i)
        id = s.add(sum, s.getFutureResult<int>(id), 1);
    EXPECT_EQ(s.getResult<int>(id), 11);
}

TEST(TaskScenario, Memoization_SingleExecution) {
    TTaskScheduler s;
    int calls = 0;
    auto id = s.add([&calls] { ++calls; return 7; });
    EXPECT_EQ(s.getResult<int>(id), 7);
    EXPECT_EQ(s.getResult<int>(id), 7);
    EXPECT_EQ(calls, 1);
}

TEST(TaskScenario, String_Concatenation) {
    TTaskScheduler s;
    auto hello = s.add([] { return std::string("Hello "); });
    auto world = s.add([] { return std::string("World");   });
    auto id = s.add([](const std::string& a,const std::string& b){ return a + b; },
                    s.getFutureResult<std::string>(hello),
                    s.getFutureResult<std::string>(world));
    EXPECT_EQ(s.getResult<std::string>(id), "Hello World");
}

TEST(TaskScenario, SameFuture_UsedInTwoBranches) {
    TTaskScheduler s;
    auto base = s.add([] { return 10; });
    auto a = s.add(sum, s.getFutureResult<int>(base), 5);
    auto b = s.add(sum, s.getFutureResult<int>(base), -3);
    auto total = s.add(sum, s.getFutureResult<int>(a), s.getFutureResult<int>(b));
    EXPECT_EQ(s.getResult<int>(total), 22);
}


TEST(TaskScenario, MultiplePathsToOneResult) {
    TTaskScheduler s;
    auto base = s.add([] { return 8; });
    auto d1 = s.add(sum, s.getFutureResult<int>(base), 2);  // 10
    auto d2 = s.add(sum, s.getFutureResult<int>(base), 5);  // 13
    auto id = s.add(sum, s.getFutureResult<int>(d1), s.getFutureResult<int>(d2));
    EXPECT_EQ(s.getResult<int>(id), 23);
}

TEST(TaskScenario, Task0_LambdaNoArgs) {
    TTaskScheduler s;
    auto id = s.add([] { return -2; });
    EXPECT_EQ(s.getResult<int>(id), -2);
}

// Simple functions to use in tests
int add(int a, int b) {
    return a + b;
}

int subtract(int a, int b) {
    return a - b;
}

int multiply(int a, int b) {
    return a * b;
}

int square(int x) {
    return x * x;
}

int incrementByOne(int x) {
    return x + 1;
}

std::string concatenate(std::string a, std::string b) {
    return a + b;
}

// Mock class for testing method calls
class Calculator {
public:
    virtual ~Calculator() = default;
    virtual int add(int a) const { return a + 1; }
};

// Tests for TaskID class
TEST(TaskIDTest, Comparison) {
    TaskID id1(1);
    TaskID id2(2);
    TaskID id3(1);

    EXPECT_TRUE(id1 < id2);
    EXPECT_FALSE(id2 < id1);
    EXPECT_FALSE(id1 < id3);
    EXPECT_FALSE(id3 < id1);
}

// Tests for FutureResult class
TEST(FutureResultTest, GetID) {
    TaskID id(42);
    FutureResult<int> future(id);

    EXPECT_EQ(future.getID().operator<(TaskID(43)), true);
    EXPECT_EQ(future.getID().operator<(TaskID(41)), false);
}

// Tests for Arg class
TEST(ArgTest, ValueArg) {
    Arg<int> arg(42);

    EXPECT_TRUE(arg.isNow());
}

TEST(ArgTest, FutureArg) {
    TaskID id(42);
    FutureResult<int> future(id);
    Arg<int> arg(future);

    EXPECT_FALSE(arg.isNow());
    EXPECT_EQ(arg.getFutureId().operator<(TaskID(43)), true);
    EXPECT_EQ(arg.getFutureId().operator<(TaskID(41)), false);
}

// Tests for TTaskScheduler with simple functions
TEST(TaskSchedulerTest, SimpleFunction) {
    TTaskScheduler scheduler;

    TaskID id = scheduler.add(incrementByOne, 5);
    int result = scheduler.getResult<int>(id);

    EXPECT_EQ(result, 6);
}

TEST(TaskSchedulerTest, TwoArgFunction) {
    TTaskScheduler scheduler;

    TaskID id = scheduler.add(add, 2, 3);
    int result = scheduler.getResult<int>(id);

    EXPECT_EQ(result, 5);
}

TEST(TaskSchedulerTest, ChainedTasks) {
    TTaskScheduler scheduler;

    TaskID id1 = scheduler.add(add, 2, 3);
    FutureResult<int> future1 = scheduler.getFutureResult<int>(id1);

    TaskID id2 = scheduler.add(multiply, future1, 4);
    int result = scheduler.getResult<int>(id2);

    EXPECT_EQ(result, 20); // (2+3) * 4 = 20
}

TEST(TaskSchedulerTest, MultipleChainedTasks) {
    TTaskScheduler scheduler;

    TaskID id1 = scheduler.add(add, 2, 3);
    FutureResult<int> future1 = scheduler.getFutureResult<int>(id1);

    TaskID id2 = scheduler.add(multiply, future1, 4);
    FutureResult<int> future2 = scheduler.getFutureResult<int>(id2);

    TaskID id3 = scheduler.add([](int x, int dummy) { return square(x); }, future2, 0);
    int result = scheduler.getResult<int>(id3);

    EXPECT_EQ(result, 400); // ((2+3) * 4)^2 = 400
}

TEST(TaskSchedulerTest, DependencyGraph) {
    TTaskScheduler scheduler;

    TaskID id1 = scheduler.add(add, 2, 3);
    FutureResult<int> future1 = scheduler.getFutureResult<int>(id1);

    TaskID id2 = scheduler.add(add, 4, 5);
    FutureResult<int> future2 = scheduler.getFutureResult<int>(id2);

    TaskID id3 = scheduler.add(multiply, future1, future2);
    int result = scheduler.getResult<int>(id3);

    EXPECT_EQ(result, 5 * 9); // (2+3) * (4+5) = 5 * 9 = 45
}

TEST(TaskSchedulerTest, ExecuteAll) {
    TTaskScheduler scheduler;

    TaskID id1 = scheduler.add(add, 2, 3);
    FutureResult<int> future1 = scheduler.getFutureResult<int>(id1);

    TaskID id2 = scheduler.add(multiply, future1, 4);
    FutureResult<int> future2 = scheduler.getFutureResult<int>(id2);

    TaskID id3 = scheduler.add(subtract, future2, 10);

    scheduler.executeAll();
    int result = scheduler.getResult<int>(id3);

    EXPECT_EQ(result, 10); // (2+3)*4 - 10 = 20 - 10 = 10
}

TEST(TaskSchedulerTest, DifferentTypes) {
    TTaskScheduler scheduler;

    TaskID id = scheduler.add(concatenate, std::string("Hello, "), std::string("World!"));
    std::string result = scheduler.getResult<std::string>(id);

    EXPECT_EQ(result, "Hello, World!");
}

// Test for class method
TEST(TaskSchedulerTest, ClassMethod) {
    TTaskScheduler scheduler;
    Calculator calc;

    TaskID id = scheduler.add(&Calculator::add, calc, 5);
    int result = scheduler.getResult<int>(id);

    EXPECT_EQ(result, 6); // calc.add(5) = 5+1 = 6
}

// Test with lambda functions
TEST(TaskSchedulerTest, LambdaFunction) {
    TTaskScheduler scheduler;

    auto lambda = [](int x, int y) { return x * y + 1; };
    TaskID id = scheduler.add(lambda, 3, 4);
    int result = scheduler.getResult<int>(id);

    EXPECT_EQ(result, 13); // 3*4+1 = 13
}

// Test complex dependency chain with different types
TEST(TaskSchedulerTest, ComplexDependencyChain) {
    TTaskScheduler scheduler;

    auto toString = [](int x, int dummy) { return std::to_string(x); };
    auto strLength = [](const std::string& s, int dummy) { return static_cast<int>(s.length()); };

    TaskID id1 = scheduler.add(add, 1000, 234);
    FutureResult<int> future1 = scheduler.getFutureResult<int>(id1);

    TaskID id2 = scheduler.add(toString, future1, 0);
    FutureResult<std::string> future2 = scheduler.getFutureResult<std::string>(id2);

    TaskID id3 = scheduler.add(strLength, future2, 0);
    int result = scheduler.getResult<int>(id3);

    EXPECT_EQ(result, 4); // length of "1234" is 4
}

// Edge cases
TEST(TaskSchedulerTest, EmptyScheduler) {
    TTaskScheduler scheduler;
    scheduler.executeAll();
    // Just verifying it doesn't crash
}

// Test recursive dependency resolution
TEST(TaskSchedulerTest, RecursiveDependencyResolution) {
    TTaskScheduler scheduler;

    TaskID id1 = scheduler.add(add, 1, 2);
    FutureResult<int> future1 = scheduler.getFutureResult<int>(id1);

    TaskID id2 = scheduler.add(add, future1, 3);
    FutureResult<int> future2 = scheduler.getFutureResult<int>(id2);

    TaskID id3 = scheduler.add(add, future2, 4);
    FutureResult<int> future3 = scheduler.getFutureResult<int>(id3);

    int result = scheduler.getResult<int>(id3);

    EXPECT_EQ(result, 10);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}


