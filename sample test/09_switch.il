# 09 - switch statements with int, negative, and char selectors
main {
    int day = 3;
    switch (day) {
        case 1: { print("Monday"); }
        case 2: { print("Tuesday"); }
        case 3: { print("Wednesday"); }
        default: { print("Unknown"); }
    }

    int offset = -2;
    switch (offset) {
        case -2: { print("Negative two"); }
        case 0: { print("Zero"); }
        default: { print("Other"); }
    }

    char grade = 'B';
    switch (grade) {
        case 'A': { print("Excellent"); }
        case 'B': { print("Good"); }
        default: { print("Invalid"); }
    }
}
