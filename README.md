# ObjScript

Build with `make linux` and install with `make install`. GCC with Objective-C
and `-std=c23` support, plus the Objective-C runtime, are required.

Run an Objective-C source file with:

```sh
objscript program.m [arguments...]
```

Alternatively, install ObjScript, add `#!/usr/local/bin/objscript` as the first
line of the source file, and make it executable with `chmod +x program.m`.
Then run `./program.m [arguments...]`.

Arguments are passed to the program. ObjScript removes the temporary executable
after compilation or execution fails as well as after successful execution, and
returns the compiler's or program's exit status. Temporary files are created
under `TMPDIR`, or `/tmp` if it is unset. Interrupting the runner itself can
leave temporary files behind.

Run the tests with `make test`.
