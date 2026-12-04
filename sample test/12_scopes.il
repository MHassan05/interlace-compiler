# 12 - Nested scopes and variable shadowing
main {
    int value = 10;
    print(value);

    {
        int value = 20;
        print(value);
    }

    if (true) {
        int value = 30;
        print(value);
    }

    print(value);
}
