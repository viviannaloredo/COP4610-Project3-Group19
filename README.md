# COP4610 Project 3 - FAT32 File System Utility

**Group 19**

This project implements a shell in C that reads and modifies a FAT32 file system image. The shell allows users to navigate, create, read, update, and delete files and directories within the image.

## Group Members

- Vivianna Loredo
- Damian Abrego
- Xavier Rosario

## Division of Labor

| Part | Responsibilities | Assigned Members |
| --- | --- | --- |
| Part 1 - Mounting | Mount the image, `info`, `exit` | Vivianna, Xavier |
| Part 2 - Navigation | `cd`, `ls` | Vivianna, Damian |
| Part 3 - Create | `mkdir`, `creat` | Vivianna, Xavier |
| Part 4 - Read | `open`, `close`, `lsof`, `lseek`, `read` | Damian, Xavier |
| Part 5 - Update | `write`, `mv` | Damian, Xavier |
| Part 6 - Delete | `rm`, `rmdir` | Damian, Vivianna |

Vivianna set up the repository and shared FAT32 functions, implemented Parts 1, 2, 3, and 6, and tested the code on macOS and linprog. Damian and Xavier worked on Parts 4 and 5, including the open-file table, reading, writing, and moving files and directories. Their work was merged from Xavier's branch after integration and testing on linprog.

## File Listing

| File | Description |
| --- | --- |
| `src/main.c` | Main shell loop and command handling |
| `src/lexer.c` | Input parsing and tokenization |
| `src/mount.c` | Image mounting, boot sector information, and cleanup |
| `src/fat32.c` | Shared FAT32 and image access functions |
| `src/directory.c` | Directory lookup and entry management |
| `src/navigation.c` | Directory navigation and listing |
| `src/allocation.c` | Cluster allocation and FAT updates |
| `src/create.c` | File and directory creation |
| `src/open_files.c` | Open-file table, modes, and offsets |
| `src/read.c` | Reading file data across clusters |
| `src/write.c` | Writing file data and extending cluster chains |
| `src/move.c` | Moving and renaming files and directories |
| `src/delete.c` | Deletion and cluster reclamation |
| `include/fat32.h` | Shared structures and function declarations |
| `include/lexer.h` | Tokenizer declarations |
| `Makefile` | Builds and cleans the project |
| `.gitignore` | Excludes generated files and test images |
| `README.md` | Project documentation |

## How to Compile and Execute

The project uses C99, GCC, Make, and the standard C library. From the project directory on linprog, run:

```bash
make
```

This creates the executable `bin/filesys`. Place the extracted `fat32.img` provided on Canvas in the project directory and run:

```bash
./bin/filesys fat32.img
```

You can also use `make run`. Enter `exit` to close the program and `make clean` from the terminal to remove the generated build files.

## Group Meetings

| Date | Format | Discussion |
| --- | --- | --- |
| Nov 17, 2026 | Virtual | Reviewed the project requirements and divided the work. |
| Nov 30, 2026 | Virtual | Discussed project progress and remaining work. |
| Dec 4, 2026 | Virtual | Reviewed testing and integration. |

## Testing

All 15 required commands were tested on linprog. Testing included nested directories, multi-cluster reads and writes, moving and renaming, open-file permissions, the 10-file limit, invalid commands, deletion, and persistence after restarting.

The cross-cluster test verified 1,224 bytes of file data. After deleting the test files and directories, `fsck.fat -n` reported 226 files and 580 allocated clusters, matching the original image, with no filesystem errors reported. Valgrind reported 122 allocations and 122 frees, 0 bytes in use at exit, and 0 memory errors. The longest source line was 99 characters.

## Bugs / Known Issues

No issues were observed during the final integration tests.

## Extra Credit

None implemented.

## Considerations

Changes are made directly to the image, so testing should be done on a copy. Long filenames and multi-component paths are not supported, in accordance with the project assumptions. The FAT32 image, object files, and generated executable are not included in the repository.
