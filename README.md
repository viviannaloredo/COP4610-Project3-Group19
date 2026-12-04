# COP4610 Project 3 - FAT32 File System Utility

**Group 19**

This project implements a shell in C that reads and modifies a FAT32 file system image. The shell keeps track of the current directory inside the image and allows users to navigate, create, read, update, and delete files and directories as each part is implemented.

## Group Members

- Vivianna Loredo - [FSU email]
- Damian Abrego - [FSU email]
- Xavier Rosario - [FSU email]

## Division of Labor

| Part | Responsibilities | Assigned Members |
| --- | --- | --- |
| Part 1 - Mounting | Mount the image, `info`, `exit` | Vivianna, Xavier |
| Part 2 - Navigation | `cd`, `ls` | Vivianna, Damian |
| Part 3 - Create | `mkdir`, `creat` | Vivianna, Xavier |
| Part 4 - Read | `open`, `close`, `lsof`, `lseek`, `read` | Damian, Xavier |
| Part 5 - Update | `write`, `mv` | Damian, Xavier |
| Part 6 - Delete | `rm`, `rmdir` | Damian, Vivianna |

Vivianna completed the initial implementation of Parts 1, 2, 3, and 6, set up the shared FAT32 structures and helper functions, and tested the commands on macOS and linprog. Damian and Xavier are assigned Parts 4 and 5, along with the shared sections listed above. Their final contributions will be added once their code is integrated.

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
| `src/delete.c` | File and directory deletion and cluster reclamation |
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

Place the extracted `fat32.img` provided on Canvas in the project directory and run:

```bash
./bin/filesys fat32.img
```

You can also run `make run`. Enter `exit` to close the program. To remove the executable and object files, run `make clean`.

## Group Meetings

| Date | Format | Discussion |
| --- | --- | --- |
| Nov 17, 2026 | Virtual | Reviewed the project requirements and divided the work. |
| Nov 30, 2026 | Virtual | Discussed project progress and the remaining implementation. |
| Dec 4, 2026 | Virtual | Reviewed testing and integration. |

## Testing

Parts 1, 2, 3, and 6 compiled and passed functionality tests on macOS and linprog. We tested valid and invalid commands, nested directories, multi-cluster directory listings, creation, deletion, and persistence. The original and test images passed `fsck.fat -n` on linprog. Both reported 226 files and 580 allocated clusters after the create/delete test.

## Bugs / Known Issues

Parts 4 and 5 are pending integration. Open-file deletion protection still needs to be tested with the actual `open` and `close` commands. No issues were observed in the completed functionality tests.

## Extra Credit

None implemented at this stage.

## Considerations

Changes are made directly to the image, so testing should be done on a copy. The FAT32 image, object files, and generated executable are not included in the repository.
