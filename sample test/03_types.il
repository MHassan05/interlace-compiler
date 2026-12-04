# 03 - All five primitive types and implicit int-to-float promotion
main {
    int count = 7;
    float ratio = 1.5;
    char letter = 'A';
    string name = "Interlace";
    bool ready = true;

    print(count);
    print(ratio);
    print(letter);
    print(name);
    print(ready);

    print(count + ratio);
    print(count == 7);
    print(letter == 'A');
    print(name == "Interlace");
    print(ready and true);
}
