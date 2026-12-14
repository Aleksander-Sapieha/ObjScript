#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static int run_command(char *const args[]) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }
    if (pid == 0) {
        execvp(args[0], args);
        perror(args[0]);
        _exit(127);
    }

    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            perror("waitpid");
            return 1;
        }
    }
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        return 128 + WTERMSIG(status);
    }
    fprintf(stderr, "Unexpected child process status.\n");
    return 1;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <source_file> [arguments...]\n", argv[0]);
        return 1;
    }

    const char *tmpdir = getenv("TMPDIR");
    if (tmpdir == NULL || tmpdir[0] == '\0') {
        tmpdir = "/tmp";
    }
    char *directory = malloc(strlen(tmpdir) + sizeof("/objscript-XXXXXX"));
    if (directory == NULL) {
        perror("malloc");
        return 1;
    }
    sprintf(directory, "%s/objscript-XXXXXX", tmpdir);
    if (mkdtemp(directory) == NULL) {
        perror("mkdtemp");
        free(directory);
        return 1;
    }

    char *output = malloc(strlen(directory) + sizeof("/program"));
    char *source = malloc(strlen(argv[1]) + sizeof("./"));
    if (output == NULL || source == NULL) {
        perror("malloc");
        free(output);
        free(source);
        if (rmdir(directory) != 0) {
            perror("rmdir");
        }
        free(directory);
        return 1;
    }
    sprintf(output, "%s/program", directory);
    sprintf(source, "%s%s", argv[1][0] == '-' ? "./" : "", argv[1]);

    char *compile_args[] = {
        "gcc", "-x", "objective-c", "-std=c23", "-o", output, source, "-lobjc", NULL
    };
    int result = run_command(compile_args);
    if (result == 0) {
        argv[1] = output;
        result = run_command(&argv[1]);
    } else {
        fprintf(stderr, "Compilation failed.\n");
    }

    if (unlink(output) != 0 && errno != ENOENT) {
        perror("unlink");
        result = 1;
    }
    if (rmdir(directory) != 0) {
        perror("rmdir");
        result = 1;
    }
    free(source);
    free(output);
    free(directory);
    return result;
}
