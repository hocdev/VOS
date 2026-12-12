#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static bool validPackage(const std::string &value) {
    if (value.empty() || value.size() > 128 || !((value[0] >= 'a' && value[0] <= 'z') ||
        (value[0] >= '0' && value[0] <= '9'))) return false;
    for (char c : value) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' || c == '.' || c == '-'))
            return false;
    }
    return true;
}

static bool validVersion(const std::string &value) {
    if (value.empty() || value.size() > 128) return false;
    for (char c : value) {
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '+' || c == ':' ||
              c == '~' || c == '_' || c == '-')) return false;
    }
    return true;
}

static int apt(const std::vector<std::string> &args) {
    std::vector<char *> argv;
    argv.push_back(const_cast<char *>("apt-get"));
    for (const auto &arg : args) argv.push_back(const_cast<char *>(arg.c_str()));
    argv.push_back(nullptr);
    const pid_t child = fork();
    if (child < 0) { std::perror("fork"); return 1; }
    if (child == 0) {
        execv("/usr/bin/apt-get", argv.data());
        std::perror("apt-get");
        _exit(127);
    }
    int status = 0;
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status)) return 1;
    return WEXITSTATUS(status);
}

int main(int argc, char **argv) {
    if (argc != 5 || geteuid() != 0) {
        std::fputs("Usage: vos-appstore-action <install|upgrade|remove> <local|remote> <package> <version|->\n", stderr);
        return 2;
    }
    const std::string action = argv[1], source = argv[2], package = argv[3], version = argv[4];
    if ((action != "install" && action != "upgrade" && action != "remove") ||
        (source != "local" && source != "remote") || !validPackage(package) ||
        (source == "remote" && action != "remove" && !validVersion(version))) {
        std::fputs("Invalid package action\n", stderr);
        return 2;
    }
    if (source == "remote" && action != "remove") {
        if (access("/etc/apt/sources.list.d/vos-appstore.list", R_OK) != 0) {
            std::fputs("VOS APT source is missing\n", stderr);
            return 2;
        }
        int result = apt({"-o", "Dir::Etc::sourcelist=/etc/apt/sources.list.d/vos-appstore.list",
                          "-o", "Dir::Etc::sourceparts=-", "update", "-qq"});
        if (result != 0) return result;
    }
    if (action == "remove") return apt({"remove", "-y", "--", package});
    const std::string requested = source == "remote" ? package + "=" + version : package;
    if (action == "upgrade") return apt({"install", "-y", "--only-upgrade", "--", requested});
    return apt({"install", "-y", "--", requested});
}
