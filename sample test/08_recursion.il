# 08 - Recursion: factorial and Fibonacci
def factorial(int n) -> int {
    if (n <= 1) { return 1; }
    return n * factorial(n - 1);
}

def fibonacci(int n) -> int {
    if (n <= 0) { return 0; }
    if (n == 1) { return 1; }
    return fibonacci(n - 1) + fibonacci(n - 2);
}

main {
    print(factorial(6));
    print(fibonacci(10));
}
