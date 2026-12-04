# 11 - Boolean parameters and the and / or / not operators
def xor(bool a, bool b) -> bool {
    return (a or b) and not (a and b);
}

def implies(bool a, bool b) -> bool {
    return not a or b;
}

main {
    print(xor(true, false));
    print(xor(true, true));
    print(implies(false, false));
    print(implies(true, false));

    bool a = true;
    bool b = false;
    print(not a);
    print(a and b);
    print(a or b);
    print(a == b);
}
