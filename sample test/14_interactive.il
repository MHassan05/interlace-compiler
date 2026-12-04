# 14 - Interactive input with read()
# Run with: ./run "sample test/14_interactive.il" "sample test/14_interactive.in"
def sum_to(int n) -> int {
    int total = 0;
    for (int i = 1; i <= n; i = i + 1) {
        total = total + i;
    }
    return total;
}

main {
    int n;
    print("How many numbers?");
    read(n);
    print(sum_to(n));

    int values[3];
    read(values[0]);
    read(values[1]);
    read(values[2]);
    print(values[0] + values[1] + values[2]);
}
