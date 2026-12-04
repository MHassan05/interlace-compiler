# 07 - Functions, parameters, return values, and promotion at calls
def square(int n) -> int {
    return n * n;
}

def average(float a, float b) -> float {
    return (a + b) / 2;
}

def sign(int n) -> int {
    if (n > 0) { return 1; }
    if (n < 0) { return -1; }
    return 0;
}

main {
    print(square(6));
    print(average(3, 5));
    print(sign(-10));
}
