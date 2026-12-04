#include <iostream>
#include <Xenoxy/Xenoxy.hpp>
#include <chrono>

int main()
{
    std::string src =R"(
fn fib(limit: int) -> int[]
{
    var a: int = 0;
    var b: int = 0;
    if(limit > 0) { a = 0; }
    if(limit > 1) { a = b + 1; }
    var idx: int = 2;
    while(idx < limit)
    {
        a = a + b;
        b = a - b;
        idx = idx + 1;
    }
    return a;
}

fn main() -> int {
    return fib(45);
}
)";


    constexpr int ITERATIONS = 10000;

    std::int64_t totalLoadTime = 0;
    std::int64_t totalRunTime = 0;

    for(int i = 0; i < ITERATIONS; i++) {
        Xenoxy::Runtime runtime;
        auto start = std::chrono::steady_clock::now();
        runtime.Load(src);
        auto loadEnd = std::chrono::steady_clock::now();
        Xenoxy::ObjectInst retVal = runtime.Run();
        // std::cout<<retVal<<std::endl;
        auto runEnd = std::chrono::steady_clock::now();

        auto elapsedRun = std::chrono::duration_cast<std::chrono::microseconds>(runEnd - loadEnd);
        auto elapsedLoad = std::chrono::duration_cast<std::chrono::microseconds>(loadEnd - start);
        totalLoadTime += elapsedLoad.count();
        totalRunTime += elapsedRun.count();
    }

    std::cout<<"FP test3"<<std::endl;
    std::cout<<"Test over "<<ITERATIONS<<" iterations:"<<std::endl;
    std::cout<<"AVG Load: "<<totalLoadTime/double(ITERATIONS)<<" us"<<std::endl;
    std::cout<<"AVG Run: "<<totalRunTime/double(ITERATIONS)<<" us"<<std::endl;
}