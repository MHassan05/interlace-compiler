# 13 - Combined features: arrays, functions, loops, switch, and floats
def is_even(int n) -> bool {
    return n % 2 == 0;
}

def max_of(int a, int b) -> int {
    if (a > b) { return a; }
    return b;
}

def clamp(float value, float low, float high) -> float {
    if (value < low) { return low; }
    if (value > high) { return high; }
    return value;
}

main {
    int data[8] = [17, -3, 42, 8, 0, 99, -15, 23];
    int count = 8;
    int maximum = data[0];
    int evens = 0;

    for (int i = 0; i < count; i = i + 1) {
        maximum = max_of(maximum, data[i]);
        if (is_even(data[i])) { evens = evens + 1; }
    }

    print(maximum);
    print(evens);

    switch (maximum % 3) {
        case 0: { print("divisible by 3"); }
        case 1: { print("remainder 1"); }
        case 2: { print("remainder 2"); }
        default: { print("unexpected"); }
    }

    float score = 87.5;
    print(clamp(score, 0.0, 100.0));
    print(clamp(120.0, 0.0, 100.0));
}
