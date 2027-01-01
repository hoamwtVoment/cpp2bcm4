#include <cctype>
#include <cstdio>

int main() {
    int (*convert[])(int) = {std::tolower, std::toupper};
    int c = 'A';
    int lower = std::tolower(c++);
    int ok = std::isupper(c) && std::islower(lower) && std::isalpha('z')
          && std::isalnum('9') && std::isdigit('0') && std::isxdigit('F')
          && std::isgraph('!') && std::isprint(' ') && std::ispunct('_')
          && std::isblank('\t') && std::isspace('\n') && std::iscntrl(127);
    std::printf("%d,%c,%c,%c,%c,%d,%d,%d,%d", ok, lower, c, convert[0]('Z'),
                convert[1]('a'), std::toupper('9'), std::tolower(255),
                std::tolower(EOF), std::toupper(EOF));
    return 0;
}
