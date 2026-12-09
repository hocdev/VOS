#include <cstdio>
#include <cstdlib>
#include <vector>
#include <unistd.h>

int main(int argc, char* argv[])
{
    char engine[] = "/usr/bin/chromium";
    char window_class[] = "--class=vos-browser";
    std::vector<char*> arguments{engine, window_class};
    arguments.insert(arguments.end(), argv + 1, argv + argc);
    arguments.push_back(nullptr);

    execv(engine, arguments.data());
    std::perror("vos-browser: /usr/bin/chromium");
    return EXIT_FAILURE;
}
