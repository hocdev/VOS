#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include <linux/magic.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <unistd.h>

int main(int argc, char* argv[])
{
    char engine[] = "/usr/bin/chromium";
    char window_class[] = "--class=vos-browser";
    char live_password_store[] = "--password-store=basic";
    char live_incognito[] = "--incognito";
    char live_first_run[] = "--no-first-run";
    char live_maximized[] = "--start-maximized";
    char end_of_options[] = "--";
    char welcome[] = "file:///usr/share/vos-browser/start.html";
    std::string profile_option;
    std::vector<char*> arguments{engine, window_class};

    if (access("/run/live/medium", F_OK) == 0) {
        // The Live user's keyring cannot be unlocked on passwordless login.
        // Use a private RAM-backed Chromium profile for this session.
        const auto uid = getuid();
        const auto runtime = "/run/user/" + std::to_string(uid);
        const auto profile = runtime + "/vos-browser";
        struct statfs filesystem {};
        struct stat directory {};
        if (statfs(runtime.c_str(), &filesystem) != 0 ||
            filesystem.f_type != TMPFS_MAGIC ||
            (mkdir(profile.c_str(), 0700) != 0 && errno != EEXIST) ||
            lstat(profile.c_str(), &directory) != 0 ||
            !S_ISDIR(directory.st_mode) || directory.st_uid != uid ||
            (directory.st_mode & 0777) != 0700) {
            std::fputs("vos-browser: Live profile requires a private runtime directory\n", stderr);
            return EXIT_FAILURE;
        }

        profile_option = "--user-data-dir=" + profile;
        arguments.push_back(profile_option.data());
        arguments.push_back(live_password_store);
        arguments.push_back(live_incognito);
        arguments.push_back(live_first_run);
        arguments.push_back(live_maximized);
    }

    arguments.insert(arguments.end(), argv + 1, argv + argc);
    if (argc == 1 || (argc == 2 && std::string_view(argv[1]) == "--")) {
        if (argc == 1) {
            arguments.push_back(end_of_options);
        }
        arguments.push_back(welcome);
    }
    arguments.push_back(nullptr);

    execv(engine, arguments.data());
    std::perror("vos-browser: /usr/bin/chromium");
    return EXIT_FAILURE;
}
