#include <iostream>
#include <Xenoxy/Xenoxy.hpp>
#include <chrono>
int main()
{
    std::string src =R"(
fn matmul(a: int[][], b: int[][]) -> int[][]
{
    var res: int[][] = new int[2][2];
    res[0][0]=a[0][0]*b[0][0]+a[0][1]*b[1][0];
    res[0][1]=a[0][0]*b[0][1]+a[0][1]*b[1][1];
    res[1][0]=a[1][0]*b[0][0]+a[1][1]*b[1][0];
    res[1][1]=a[1][0]*b[0][1]+a[1][1]*b[1][1];
    return res;
}

fn fib(limit: int) -> int
{
    var exp: int = limit;
    var base: int[][] = [[1, 1], [1, 0]];
    var res: int[][] = [[1, 0], [0, 1]];
    var curr_base: int[][] = base;
    until(exp == 0) {
        if(exp % 2 == 1) {
            res = matmul(curr_base, res);
        }
        curr_base = matmul(curr_base, curr_base);
        exp = exp / 2;
    }
    return res[0][1];
}

fn main() -> int {
    return fib(180);
}
)";
/*
    var res: int[] = new int[idx + 1];
    until(idx < 0)
    {
        res[idx] = fib(idx);
        idx = idx - 1;
    }
*/
    constexpr int ITERATIONS = 1;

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

    std::cout<<"Test over "<<ITERATIONS<<" iterations:"<<std::endl;
    std::cout<<"AVG Load: "<<totalLoadTime/double(ITERATIONS)<<" us"<<std::endl;
    std::cout<<"AVG Run: "<<totalRunTime/double(ITERATIONS)<<" us"<<std::endl;
    // Xenoxy::Runtime runtime;
    // runtime.Load(src);
    // Xenoxy::ObjectInst res = runtime.Run();
    // std::cout<<res<<std::endl;
}