# Linux by Hand, Part 2: A Prompt That Listens

### Write your own shell in about 130 lines of C, with `ls`, `cat` and `poweroff`. Then find out why `cd` can never be a normal program.

![Your own commands, on your own prompt](images/01-cover.png)

You type `ls` and press Enter. A list of files appears.

**But who was listening?**

Not the kernel. The kernel has no prompt, and it has never heard of `ls`. A normal program was waiting for your keys. It is called a **shell**. On Ubuntu, that program is `bash`. Today, you write your own.

In [Part 1](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3), our small Linux started, said hello, and switched itself off. It could speak, but it could not listen. By the end of this part, you will have:

- a **prompt** that waits for your commands
- your own **`ls`**, **`cat`** and **`poweroff`**
- a second program that your prompt can start, like a real system
- one script that builds everything

Here is the result:

![My own prompt, with my own commands](images/02-prompt.png)

You need the folder `~/my-linux` from Part 1, and about 30 minutes. **You don't need to compile the kernel again.** The one from Part 1 can already do everything we need today.

## A shell is a loop

A shell sounds like a big thing. But every shell, also `bash`, does the same four steps again and again:

1. Print a prompt.
2. Wait for a line of text.
3. Run the program with that name.
4. Go back to 1.

Steps 1, 2 and 4 are easy. Step 3 is the interesting one, because Linux has a strange way to start a program.

**There is no "start a new program" button.** There are two calls, and you need both:

- **`fork()`** makes a copy of the running program. Now there are two of them, and they are almost the same.
- **`execv()`** replaces the running program with another one. The process number stays the same, but the code is new.

So the shell first copies itself, and then the copy turns into the program you asked for. The original waits.

![How a shell starts a program: copy, replace, wait](images/03-fork-exec.png)

This is how almost every program on your Ubuntu starts, too. It is also why every process has a **parent**: the one that made the copy.

## What you build today

Everything happens in the same folder as before. If your terminal is new, type `cd ~/my-linux` first.

```
my-linux/
├── init.c               you replace this   (Step 1)
├── hello.c              you type this      (Step 2)
├── files.list           you replace this   (Step 3)
├── build.sh             you type this      (Step 3)
├── init                 the prompt, compiled
├── hello                the second program, compiled
├── initramfs.gz         your packed system
└── ...                  the other files from Part 1
```

The line above each box tells you what to do with it:

- **📄 New file:** create this file, and put the text of the box into it.
- **♻️ Replace the file:** the file is already there. Delete all its text, and put the text of the box into it.
- **▶️ Run in the terminal:** type this into the terminal of your Ubuntu.
- **⌨️ Type in Linux by Hand:** type this into the QEMU window, at your own prompt.

**The easy way to replace a file** is to delete it and create it again. For `init.c`, type `rm init.c`, and then `nano init.c`. Paste with Ctrl+Shift+V, save with Ctrl+O and Enter, and close with Ctrl+X.

## Step 1: Write the shell

In Part 1, process number 1 was about ten lines. This one is longer, but it is made of small pieces. Copy it first. Then we read it together, from the bottom to the top.

**♻️ Replace the file: `~/my-linux/init.c`**

```
/* init.c: process number 1, and the prompt of Linux by Hand */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/reboot.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/wait.h>

/* info: what is this computer? */
static void info(void)
{
    struct utsname name;
    struct sysinfo mem;

    uname(&name);
    sysinfo(&mem);
    printf("Kernel : %s %s\n", name.sysname, name.release);
    printf("Memory : %lu MB, %lu MB free\n",
           mem.totalram * mem.mem_unit >> 20, mem.freeram * mem.mem_unit >> 20);
    printf("Running: for %ld seconds\n", mem.uptime);
}

/* ls FOLDER: print the names in a folder */
static void ls(const char *path)
{
    DIR *folder = opendir(path);
    struct dirent *entry;

    if (!folder) {
        printf("ls: %s: %s\n", path, strerror(errno));
        return;
    }
    while ((entry = readdir(folder)))
        if (entry->d_name[0] != '.')        /* names with a dot are hidden */
            printf("%s  ", entry->d_name);
    printf("\n");
    closedir(folder);
}

/* cat FILE: print a file, letter by letter */
static void cat(const char *path)
{
    FILE *file = fopen(path, "r");
    int letter;

    if (!file) {
        printf("cat: %s: %s\n", path, strerror(errno));
        return;
    }
    while ((letter = fgetc(file)) != EOF)
        putchar(letter);
    fclose(file);
}

/* write FILE SOME WORDS: put the words into a file */
static void write_file(char **word, int count)
{
    FILE *file = fopen(word[1], "w");

    if (!file) {
        printf("write: %s: %s\n", word[1], strerror(errno));
        return;
    }
    for (int i = 2; i < count; i++)
        fprintf(file, "%s ", word[i]);
    fprintf(file, "\n");
    fclose(file);
}

/* poweroff and reboot */
static void power(int how)
{
    sync();                                 /* save everything first */
    reboot(how);
}

/* any other word: run the program /bin/WORD */
static void run(char **word)
{
    char path[200];
    pid_t child;

    snprintf(path, sizeof path, "/bin/%s", word[0]);
    child = fork();                         /* now there are two of us */
    if (child == 0) {                       /* I am the copy */
        setsid();
        ioctl(0, TIOCSCTTY, 1);             /* Ctrl+C stops me, not the shell */
        execv(path, word);                  /* I become the program */
        printf("%s: %s\n", word[0], errno == ENOENT
               ? "command not found. Type: help" : strerror(errno));
        fflush(stdout);
        _exit(1);
    }
    while (wait(NULL) != child)             /* I am the shell: I wait */
        ;
}

int main(void)
{
    char line[256], *word[32];

    printf("\nWelcome to Linux by Hand! Type: help\n");
    for (;;) {
        printf("\n# ");                     /* 1. print the prompt */
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) {   /* 2. wait for a line */
            clearerr(stdin);
            continue;
        }

        int count = 0;                      /* cut the line into words */
        for (char *w = strtok(line, " \t\n"); w && count < 31; w = strtok(NULL, " \t\n"))
            word[count++] = w;
        word[count] = NULL;
        if (count == 0)
            continue;

        /* 3. do what the first word says */
        if (!strcmp(word[0], "help"))
            printf("Commands: info, ls, cat, write, reboot, poweroff\n"
                   "Programs: type ls /bin to see them\n");
        else if (!strcmp(word[0], "info"))
            info();
        else if (!strcmp(word[0], "ls"))
            ls(count > 1 ? word[1] : "/");
        else if (!strcmp(word[0], "cat") && count > 1)
            cat(word[1]);
        else if (!strcmp(word[0], "write") && count > 2)
            write_file(word, count);
        else if (!strcmp(word[0], "reboot"))
            power(RB_AUTOBOOT);
        else if (!strcmp(word[0], "poweroff"))
            power(RB_POWER_OFF);
        else
            run(word);
    }                                       /* 4. and again */
}
```

### The loop, in `main`

This is the whole idea of the article. `for (;;)` means "forever". It prints `#`, waits for a line with `fgets`, and cuts the line into words with `strtok`. If you type `cat /note.txt`, then `word[0]` is `cat` and `word[1]` is `/note.txt`.

Then it compares the first word with the names it knows. If no name fits, it calls `run`, and `run` looks for a program in `/bin`.

Do you remember the kernel panic from Part 1? **PID 1 must never end.** That is why this loop has no way out. Even Ctrl+D, which closes `bash`, only gives you a new prompt here.

### The copy, in `run`

`fork()` is called once, but it returns **twice**: once in the original and once in the copy. The copy gets the number 0. The original gets the process number of the copy. This is how each of them knows who it is.

- **The copy** calls `execv()` and becomes the new program. The line below it runs only if that did not work, for example because the program does not exist.
- **The original** calls `wait()` and sleeps until the copy has finished.

The two lines with `setsid` and `TIOCSCTTY` give the keyboard to the new program. Because of them, Ctrl+C stops the program and not your shell.

### The commands, in `ls`, `cat` and `write_file`

Each one is just a few lines. `ls` opens a folder and prints one name after the other. `cat` opens a file and prints one letter after the other. The famous commands have many more options, but this is their heart.

## Step 2: Write a second program

A shell needs something to start. This program says who it is, counts down, and ends.

**📄 New file: `~/my-linux/hello.c`**

```
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    printf("Hello from C! I am process %d, started by process %d.\n",
           getpid(), getppid());
    for (int i = 3; i > 0; i--) {
        printf("%d ...\n", i);
        sleep(1);
    }
    printf("Goodbye!\n");
    return 0;
}
```

Note the `return 0` at the end. This program **may** end, because it is not PID 1. Its parent is waiting for it.

## Step 3: One script to build everything

The new system has one more folder, `/bin`, and one more program in it.

**♻️ Replace the file: `~/my-linux/files.list`**

```
dir   /dev                   0755 0 0
nod   /dev/console           0600 0 0 c 5 1
dir   /bin                   0755 0 0
file  /init           init   0755 0 0
file  /bin/hello      hello  0755 0 0
```

In Part 1, you typed the same commands again after every change. That gets boring. A **shell script** is a text file with commands, and the terminal runs them from top to bottom.

**📄 New file: `~/my-linux/build.sh`**

```
#!/bin/bash
# build.sh: compile the programs and pack them into initramfs.gz
set -e                  # stop at the first error
cd ~/my-linux

gcc -static -O2 -Wall -o init init.c
gcc -static -O2 -Wall -o hello hello.c
./gen_init_cpio files.list | gzip > initramfs.gz

echo "Done!"
```

The line `set -e` is important. Without it, the script would go on after a mistake and still say `Done!`.

Now run it.

**▶️ Run in the terminal:**

```
bash build.sh
```

You should see `Done!`, and nothing else. If you see an error, it names the file and the line. Compare that line with the article.

**✅ New in your folder:** `hello.c`, `hello` and `build.sh`.

## Step 4: Talk to your Linux

This is the same start command as in Part 1.

**▶️ Run in the terminal:**

```
qemu-system-x86_64 -kernel vmlinuz -initrd initramfs.gz -append quiet
```

After a few seconds, there it is: a `#`, and a cursor that waits for **you**. Click into the window, and type these commands, one at a time.

**⌨️ Type in Linux by Hand:**

```
help
ls /
info
hello
```

![hello runs as a child of process number 1](images/04-hello.png)

`ls /` shows one folder that is not in our list: `root`. The kernel always makes it by itself.

Look at the line of `hello`. It has its own process number, and it was **started by process 1**. That is you! Your shell made a copy of itself, and the copy became `hello`.

Now make a file, and read it.

**⌨️ Type in Linux by Hand:**

```
write /note.txt my first file
cat /note.txt
ls /
```

Your file is in the list. Now type a word that does not exist, and then switch the computer off, with your own command.

**⌨️ Type in Linux by Hand:**

```
banana
poweroff
```

The window closes. **You just used a computer on which you wrote every command yourself.**

### One small surprise

Start the system again with the same command, and look for your note.

**▶️ Run in the terminal:**

```
qemu-system-x86_64 -kernel vmlinuz -initrd initramfs.gz -append quiet
```

**⌨️ Type in Linux by Hand:**

```
cat /note.txt
poweroff
```

`No such file or directory`. The file is gone, because our system lives only in memory. Every start is a fresh start. In Part 5, we install the system on a disk, and then your files stay.

## Why `cd` can never be a normal program

On our system, there are two kinds of commands:

- **Built into the shell:** `ls`, `cat` and `poweroff` are functions inside `init.c`.
- **Programs:** `hello` is its own file in `/bin`.

On Ubuntu, `ls` and `cat` are programs. They could be programs here, too. I put them into the shell because it saves files and typing.

But one famous command **must** be built in, on every system: `cd`, which changes the current folder.

Think about what `run` does. It makes a copy, and the copy becomes the program. If `cd` were a program, then the **copy** would go to another folder, and then it would end. The shell itself would still be in the old folder. Nothing would have happened!

So the shell must do it alone, without `fork`. If someone asks you in an interview why there is no useful program called `cd`, now you know the answer.

## If something goes wrong

- **Nothing happens when you type:** click into the QEMU window first.
- **The mouse is stuck in the window:** press Ctrl+Alt+G.
- **`hello: command not found`:** the program is not in your system. Check the last line of `files.list`, and run `bash build.sh` again.
- **The old text from Part 1 appears:** you did not build again. Run `bash build.sh`.
- **`Attempted to kill init!`:** your `main` has ended. Check that the `for (;;)` loop is complete.
- **You cannot paste into the QEMU window:** that is normal. It is a real screen with a real keyboard, so you have to type.

## Four things to remember

- A shell is a loop: prompt, line, run, repeat.
- Linux starts a program in two steps. `fork()` makes a copy, and `execv()` turns the copy into the new program.
- Every process has a parent, and the parent waits for it with `wait()`.
- **The commands you use every day are small C programs.** Someone wrote them, and you can too.

## Your turn: add `cd`

You know now why it must be built in. So build it in! You need the C function `chdir("/folder")`, two more lines in `main`, and a small change in `ls`, so that it shows the current folder (its name is `"."`) and not always `/`.

**Write your two lines in the comments,** or the name of another command that you added. I would like to see what your prompt can do.

## What comes next in this series

**Keep your `~/my-linux` folder.** All the next parts build on it.

- **Part 3: Apps in Go, Rust and Python.** Until now, everything is written in C. But the kernel does not care about the language. You will write the same small app in four languages, run them all from your own prompt, and compare their sizes. The biggest one needs almost 40 times more space than the smallest.
- **Part 4: Boot it from a USB stick,** with a real bootloader.
- **Part 5: Install it on a disk,** so that your files stay.
- **Part 6: Add a splash screen,** like Ubuntu.

Cannot wait? The complete guide and all the code are free on GitHub: https://github.com/rabbicse/mehmet-linux

## 🙌 Thanks for Reading!

This article is part of the **"Linux by Hand"** series, where we build a small, complete Linux system from scratch: from the first 512 bytes to a system that installs itself on a disk.

If you enjoyed this article, **follow me** to get Part 3, and for more content on software architecture, AI, Machine Learning, Python, Java, .NET, Golang, DevOps and CI/CD, Linux, cloud-native development and event-driven systems.

Your 👏 claps, comments, and shares help keep this knowledge flowing to the community!

## 📌 Let's Connect

💼 LinkedIn

💻 [GitHub](https://github.com/rabbicse)

📰 Newsletter — Stay updated with fresh content & insights

🎥 YouTube — Tutorials & architecture deep dives

💬 **Have feedback, questions, or topic suggestions?** Drop a comment — I'd love to hear from you.

🚀 **Let's keep building, one small program at a time!**
