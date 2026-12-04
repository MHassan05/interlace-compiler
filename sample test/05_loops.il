# 05 - while, do-while, and for loops
main {
    int i = 1;
    int sum = 0;

    while (i <= 5) {
        sum = sum + i;
        i = i + 1;
    }
    print(sum);

    int countdown = 3;
    do {
        print(countdown);
        countdown = countdown - 1;
    } while (countdown > 0);

    for (int j = 0; j < 4; j = j + 1) {
        print(j * j);
    }
}
