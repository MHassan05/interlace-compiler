# 04 - if / else, comparisons, and false branch handling
main {
    int score = 75;

    if (score >= 90) {
        print("Grade A");
    } else {
        if (score >= 75) {
            print("Grade B");
        } else {
            print("Grade C");
        }
    }

    int number = -4;
    if (number < 0 and number != -1) {
        print("Negative, not minus one");
    } else {
        print("Other");
    }

    bool is_valid = number <= 0 or score == 75;
    if (is_valid) {
        print("Valid");
    }
}
