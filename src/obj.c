#define _POSIX_C_SOURCE 200809L

#define TERMINAL_H_IMPLEMENTATION

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <sourceguy/terminal.h>
#include <sourceguy/print.h>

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

static int prepare_source(const char *source, const char *temporary, int *has_shebang) {
    FILE *input = fopen(source, "rb");
    if (input == NULL) {
        perror(source);
        return -1;
    }

    int first = fgetc(input);
    int second = first == '#' ? fgetc(input) : EOF;
    if (ferror(input)) {
        perror(source);
        fclose(input);
        return -1;
    }
    *has_shebang = first == '#' && second == '!';
    if (!*has_shebang) {
        if (fclose(input) != 0) {
            perror(source);
            return -1;
        }
        return 0;
    }

    int ch;
    while ((ch = fgetc(input)) != '\n' && ch != EOF) {
    }
    if (ferror(input)) {
        perror(source);
        fclose(input);
        return -1;
    }

    FILE *copy = fopen(temporary, "wb");
    if (copy == NULL) {
        perror(temporary);
        fclose(input);
        return -1;
    }
    int write_failed = fputs("#line 2 \"", copy) == EOF;
    for (const unsigned char *p = (const unsigned char *)source; *p; ++p) {
        if (*p == '"' || *p == '\\') {
            write_failed |= fputc('\\', copy) == EOF;
            write_failed |= fputc(*p, copy) == EOF;
        } else if (*p < 32 || *p == 127) {
            write_failed |= fprintf(copy, "\\%03o", *p) < 0;
        } else {
            write_failed |= fputc(*p, copy) == EOF;
        }
    }
    write_failed |= fputs("\"\n", copy) == EOF;
    char buffer[8192];
    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), input)) > 0) {
        if (fwrite(buffer, 1, count, copy) != count) {
            write_failed = 1;
            break;
        }
    }
    int failed = 0;
    if (ferror(input)) {
        perror(source);
        failed = 1;
    }
    if (fclose(copy) != 0) {
        write_failed = 1;
    }
    if (write_failed) {
        fprintf(stderr, "Failed to write temporary source file: %s\n", temporary);
        failed = 1;
    }
    if (fclose(input) != 0) {
        perror(source);
        failed = 1;
    }
    return failed ? -1 : 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        set_color(TERMINAL_COLOR_RED);
        set_text_style(TERMINAL_TEXT_BOLD);
        errorln("Usage:", argv[0], "<source_file> [arguments...]");
        set_color(TERMINAL_COLOR_DEFAULT);
        set_text_style(TERMINAL_TEXT_DEFAULT);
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
    char *temporary = malloc(strlen(directory) + sizeof("/source.m"));
    char *source = malloc(strlen(argv[1]) + sizeof("./"));
    char *include_dir = malloc(strlen(argv[1]) + sizeof("./"));
    if (output == NULL || temporary == NULL || source == NULL || include_dir == NULL) {
        perror("malloc");
        free(output);
        free(temporary);
        free(source);
        free(include_dir);
        if (rmdir(directory) != 0) {
            perror("rmdir");
        }
        free(directory);
        return 1;
    }
    sprintf(output, "%s/program", directory);
    sprintf(temporary, "%s/source.m", directory);
    sprintf(source, "%s%s", argv[1][0] == '-' ? "./" : "", argv[1]);
    strcpy(include_dir, source);
    char *slash = strrchr(include_dir, '/');
    if (slash == NULL) {
        strcpy(include_dir, ".");
    } else if (slash == include_dir) {
        slash[1] = '\0';
    } else {
        *slash = '\0';
    }

    char *compile_args[] = {
        "gcc", "-x", "objective-c", "-std=c23", "-o", output, source, "-lobjc", NULL
    };
    char *script_compile_args[] = {
        "gcc", "-x", "objective-c", "-std=c23", "-iquote", include_dir,
        "-o", output, temporary, "-lobjc", NULL
    };
    int has_shebang = 0;
    int result = 1;
    if (prepare_source(source, temporary, &has_shebang) == 0) {
        result = run_command(has_shebang ? script_compile_args : compile_args);
    }
    if (result == 0) {
        argv[1] = output;
        result = run_command(&argv[1]);
    } else {
        set_color(TERMINAL_COLOR_RED);
        set_text_style(TERMINAL_TEXT_BOLD);
        errorln("Compilation failed.");
        set_text_style(TERMINAL_TEXT_DEFAULT);
        set_color(TERMINAL_COLOR_DEFAULT);
    }

    if (unlink(output) != 0 && errno != ENOENT) {
        perror("unlink");
        result = 1;
    }
    if (unlink(temporary) != 0 && errno != ENOENT) {
        perror("unlink");
        result = 1;
    }
    if (rmdir(directory) != 0) {
        perror("rmdir");
        result = 1;
    }
    free(source);
    free(include_dir);
    free(temporary);
    free(output);
    free(directory);
    return result;
}
