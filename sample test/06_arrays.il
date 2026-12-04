# 06 - Arrays: initialization, indexed reads, and indexed writes
main {
    int squares[5] = [0, 1, 4, 9, 16];
    int total = 0;

    for (int i = 0; i < 5; i = i + 1) {
        total = total + squares[i];
        print(squares[i]);
    }
    print(total);

    char vowels[3] = ['a', 'e', 'i'];
    print(vowels[1]);

    squares[0] = 100;
    print(squares[0]);
}
