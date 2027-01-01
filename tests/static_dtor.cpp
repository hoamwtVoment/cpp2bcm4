struct S { S(int a) {} ~S() {} };
int main() { static S local(5); }
