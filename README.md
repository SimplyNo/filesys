# FAT32 File System Utility

A shell-like program in C that mounts a FAT32 image and lets users navigate,
create, read, write, move, and delete files and directories in the image.

## Group Members
- **Ricky Krissel**: rmk23d@fsu.edu
- **Elias Elradi**: ee23q@fsu.edu
- **Zechariah Zhong**: zmz24@fsu.edu

## Division of Labor

### Part 1: Mounting and Shell
- **Responsibilities**: Open and validate the FAT32 image, parse the boot sector,
  calculate the data-region layout, perform low-level FAT and cluster I/O, and
  implement the shell loop, `info`, and `exit` commands.
- **Assigned to**: Ricky Krissel

### Part 2: Navigation
- **Responsibilities**: Iterate directory entries, convert 8.3 names, track the
  current working directory and path, and implement `cd` and `ls`.
- **Assigned to**: Elias Elradi

### Part 3: Create
- **Responsibilities**: Find directory slots and allocate clusters, build directory
  entries with timestamps, and implement `mkdir`, `creat`, and `cp`.
- **Assigned to**: Zechariah Zhong

### Part 4: Read
- **Responsibilities**: Maintain the open-file table and implement `open`, `close`,
  `lsof`, `size`, `lseek`, and `read`.
- **Assigned to**: Ricky Krissel, Elias Elradi

### Part 5: Update
- **Responsibilities**: Extend cluster chains, write across cluster boundaries,
  update file sizes, and implement `write`, `rename`, and `mv`.
- **Assigned to**: Ricky Krissel, Elias Elradi

### Part 6: Delete
- **Responsibilities**: Free cluster chains and remove directory entries, then
  implement `rm` and `rmdir`.
- **Assigned to**: Zechariah Zhong

### Extra Credit
- **Responsibilities**: Implement `dump` for hexadecimal file output and `rm -r`
  for recursive directory deletion.
- **Assigned to**: Zechariah Zhong

## File Listing

```
root/
├── src/
│   ├── main.c          # Entry point, shell loop, command dispatch, and exit
│   ├── lexer.c         # Input reading and tokenizing
│   ├── fat32.c         # FAT32 mounting, boot sector parsing, and cluster I/O
│   ├── dir.c           # Directory lookup and entry creation/removal
│   ├── state.c         # Current working directory and open-file table
│   ├── cmd_util.c      # Shared command and argument helpers
│   ├── cmd_mount.c     # Mount and information commands
│   ├── cmd_navigate.c  # cd and ls commands
│   ├── cmd_create.c    # mkdir, creat, and cp commands
│   ├── cmd_read.c      # open, close, lsof, size, lseek, and read commands
│   ├── cmd_update.c    # write, rename, and mv commands
│   ├── cmd_delete.c    # rm and rmdir commands
│   └── cmd_extra.c     # dump and rm -r commands
├── include/
│   ├── lexer.h
│   ├── fat32.h
│   ├── dir.h
│   ├── state.h
│   └── commands.h
├── README.md
└── Makefile
```

## How to Compile & Execute

### Requirements
- **Compiler**: `gcc` for C with C99 support.
- **Dependencies**: None beyond the standard C library.

### Compilation
```bash
make
```
This builds the executable at `bin/filesys`.

Use `make clean` to remove the build files.

### Execution
```bash
./bin/filesys fat32.img
```
The prompt will identify the currently mounted image and directory, for example
`fat32.img/RED/>`.

Alternatively:
```bash
make run                 # Runs bin/filesys fat32.img
make run IMG=other.img   # Runs bin/filesys with another image
```

### Commands
| Command | Description |
|---|---|
| `info` | Displays FAT32 geometry and image information |
| `exit` | Closes the image and exits |
| `cd DIRNAME` | Changes the current directory |
| `ls` | Lists entries in the current directory |
| `mkdir DIRNAME` | Creates an empty directory |
| `creat FILENAME` | Creates an empty file |
| `cp FILENAME TO` | Copies a file, creating a deep copy |
| `open FILENAME MODE` | Opens a file in read, write, or read/write mode |
| `close FILENAME` | Closes an opened file |
| `lsof` | Lists open files and their offsets |
| `size FILENAME` | Prints a file's size |
| `lseek FILENAME OFFSET` | Sets an open file's offset |
| `read FILENAME SIZE` | Reads bytes from an open file |
| `write FILENAME "STRING"` | Writes a string to an open file |
| `rename FILENAME NEW_FILENAME` | Renames a file or directory |
| `mv SRC DEST` | Moves or renames an entry |
| `rm FILENAME` | Deletes a closed file |
| `rmdir DIRNAME` | Deletes an empty directory |
| `dump FILENAME` | Hex dumps a file; extra credit |
| `rm -r DIRNAME` | Recursively deletes a directory; extra credit |

## Development Log
Each member records contributions here.

### Ricky Krissel

| Date       | Work Completed / Notes |
|------------|------------------------|
| 2026-11-27 | Part 1
| 2026-12-01 | Part 4
| 2026-12-05 | Part 5

### Elias Elradi

| Date       | Work Completed / Notes |
|------------|------------------------|
| 2026-11-27 | Part 2
| 2026-12-01 | Part 4
| 2026-12-04 | Part 5

### Zechariah Zhong

| Date       | Work Completed / Notes |
|------------|------------------------|
| 2026-12-01 | Part 3
| 2026-12-04 | Part 6
| 2026-12-05 | Extra Credit

## Meetings
Document in-person meetings, their purpose, and what was discussed.

| Date       | Attendees            | Topics Discussed | Outcomes / Decisions |
|------------|----------------------|------------------|-----------------------|
| 2026-11-27 | Ricky Krissel, Elias Elradi | Project planning | Divide work by implementation area |
| 2026-12-01 | Elias Elradi, Zechariah Zhong | Testing and integration | Resolve command and directory-entry issues |
| 2026-12-05 | Ricky Krissel, Elias Elradi, Zechariah Zhong | Final review | Verify commands and extra-credit features |

## Bugs
No known bugs

## Extra Credit
- **Extra Credit 1**: `dump FILENAME` - prints 16 bytes per line with hexadecimal
  and ASCII representations.
- **Extra Credit 2**: `rm -r DIRNAME` - recursively deletes a directory and all
  entries below it while refusing to remove opened files.

## Considerations
- Names are stored in 8.3 upper-case format and directory lookups are
  case-insensitive. Long-file-name entries are skipped and handled during deletion
  and move operations.
- The root has no `.` or `..`, so `cd .` and `cd ..` at the root remain there.
- `write` verifies available free space befoare changing the image.
- `mv` moves an entry into an existing directory or renames it; open files cannot
  be moved.
- `read` at or beyond the end reports the end of file.
