# Linux by Hand, Part 3: Apps in Go, Rust and Python

### The same small app in four languages, all running on a Linux you built yourself. One of them needs almost 40 times more space than the smallest.

![The same app in Go, Rust and Python, on your own prompt](images/01-cover.png)

*The same app in Go, Rust and Python, on your own prompt*

"To write an operating system, you must know C."

You have probably heard this. For the kernel, it is mostly true. **But for the programs that run on it, the kernel does not care at all.** It has no idea what Go, Rust or Python is. It opens a file, puts it into memory, and jumps to the first instruction.

So why can't you simply copy a Python script to a new system and start it? What does a program really need? Today, we find out by trying it on a system where **nothing** is prepared.

In [Part 1](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3), we wrote process number 1. In [Part 2](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-2-a-prompt-that-listens-4c376f844b3a), it became a prompt that starts other programs. By the end of this part, you will have:

- the same app in **C, Go, Rust and Python**, all on your own Linux
- a working **Python prompt** inside your system
- an honest comparison of their **sizes**
- a clear picture of what "it runs on my machine" really means

You need the folder `~/my-linux` from Part 2, and about 45 minutes. Some of that is waiting, because we compile the kernel once more.

## What does a program need?

A program needs two things from the system around it.

**1. Files.** Most programs are not complete. They borrow code from other files, the **libraries**, when they start. On Ubuntu, these are in folders like `/usr/lib`. Our system does not have them.

There are two ways out. You can put the libraries **into** the program. That is called a **static** program, and we already do this in C with `-static`. Or you can bring the libraries along as extra files.

**2. Kernel features.** A program asks the kernel for help with **system calls**: open a file, start a process, wait for a second. Our kernel is tiny, because we switched almost everything off. If a program asks for something that is not there, the kernel says no, and the program stops.

![What each app brings with it](images/02-what-they-need.png)

*What each app brings with it*

- **C** is happy with almost nothing.
- **Rust** is like C. Its library is built in.
- **Go** also puts everything into one file. But it includes a **runtime**, a helper that runs next to your code. When your code sleeps, the runtime does other work, and for that, it wants more from the kernel.
- **Python** is different. Your script is only a text file. Another program, the **interpreter**, reads it and does what it says. The interpreter brings hundreds of files.

## What you build today

Stay in the same folder as before. If your terminal is new, type `cd ~/my-linux` first.

```
my-linux/
├── my.config            you add lines      (Step 2)
├── build-kernel.sh      you type this      (Step 2)
├── init.c               you add lines      (Step 3)
├── hello.go             you type this      (Step 4)
├── hello.rs             you type this      (Step 4)
├── hello.py             you type this      (Step 4)
├── python.sh            you type this      (Step 5)
├── files.list           you replace this   (Step 6)
├── build.sh             you replace this   (Step 6)
├── system/              everything that goes into the new Linux
└── ...                  the other files from Parts 1 and 2
```

The line above each box tells you what to do with it:

- **📄 New file:** create this file, and put the text of the box into it.
- **♻️ Replace the file:** delete all its text, and put the text of the box into it.
- **➕ Add to the end:** open the file, go to the end, and add the text of the box.
- **🔎 Find this line:** open the file, and search for this line. In `nano`, you search with Ctrl+W. The next box tells you what to do there.
- **▶️ Run in the terminal:** type this into the terminal of your Ubuntu.
- **⌨️ Type in Linux by Hand:** type this into the QEMU window, at your own prompt.

## Step 1: Install Go and Rust

Python is already there, because Ubuntu uses it itself.

**▶️ Run in the terminal:**

```
sudo apt install -y golang-go rustc python3
```

## Step 2: Give the kernel a few more features

Go and Python need some features that we switched off in Part 1. Here is our new shopping list.

**➕ Add to the end of: `~/my-linux/my.config`**

```
# devices and information: /dev, /proc and /sys
CONFIG_DEVTMPFS=y
CONFIG_PROC_FS=y
CONFIG_SYSFS=y
# for programs that do several things at once (Go and Python)
CONFIG_FUTEX=y
CONFIG_EPOLL=y
CONFIG_EVENTFD=y
# start scripts: text files that begin with #!
CONFIG_BINFMT_SCRIPT=y
```

- **`EPOLL` and `EVENTFD`** are for the Go runtime. It uses them to wait for many things at the same time. Without them, our Go app prints its first line and then stops with `runtime: epollcreate failed`.
- **`FUTEX`** lets the parts of a program wait for each other.
- **`BINFMT_SCRIPT`** is a small and lovely one. You may know that many scripts begin with a line like `#!/usr/bin/python3`. Who reads that line? **The kernel does.** This option teaches it to.

In Part 1, you typed the commands for the kernel by hand. We will need them again in the next parts, so put them into a script.

**📄 New file: `~/my-linux/build-kernel.sh`**

```
#!/bin/bash
# build-kernel.sh: compile the kernel with the options in my.config
set -e                  # stop at the first error
cd ~/my-linux

make -C linux-7.4 O=$PWD/kernel tinyconfig
cat my.config >> kernel/.config
make -C kernel olddefconfig
make -C kernel -j$(nproc) bzImage
cp kernel/arch/x86/boot/bzImage vmlinuz
ls -lh vmlinuz
```

This takes a few minutes again.

**▶️ Run in the terminal:**

```
bash build-kernel.sh
```

The last line shows the new kernel. **Mine has grown from 1.3 MB to 1.4 MB.** That is all it costs to make Go and Python happy.

**✅ New in your folder:** `build-kernel.sh`.

## Step 3: Open three windows into the kernel

The kernel can show its knowledge as files: the devices in `/dev`, the processes in `/proc`, and the hardware in `/sys`. These files are not on any disk. The kernel makes them up at the moment you read them.

But they do not appear by themselves. Someone must **mount** them, which means: connect them to a folder. On Ubuntu, systemd does it. On our system, PID 1 is you.

**🔎 Find this line in: `~/my-linux/init.c`**

```
#include <sys/ioctl.h>
```

**➕ Add below it:**

```
#include <sys/mount.h>
```

Now go down to `main`.

**🔎 Find this line in: `~/my-linux/init.c`**

```
    char line[256], *word[32];
```

**➕ Add below it:**

```

    mount("dev",  "/dev",  "devtmpfs", 0, NULL);
    mount("proc", "/proc", "proc",     0, NULL);
    mount("sys",  "/sys",  "sysfs",    0, NULL);
```

## Step 4: One app, four languages

You already have the C version, `hello.c` from Part 2. It says who it is, counts down from 3, and says goodbye. Now write the same app three more times.

**📄 New file: `~/my-linux/hello.go`**

```
package main

import (
	"fmt"
	"os"
	"time"
)

func main() {
	fmt.Printf("Hello from Go! I am process %d, started by process %d.\n",
		os.Getpid(), os.Getppid())
	for i := 3; i > 0; i-- {
		fmt.Println(i, "...")
		time.Sleep(time.Second)
	}
	fmt.Println("Goodbye!")
}
```

**📄 New file: `~/my-linux/hello.rs`**

```
use std::os::unix::process::parent_id;
use std::{process, thread, time::Duration};

fn main() {
    println!("Hello from Rust! I am process {}, started by process {}.",
             process::id(), parent_id());
    for i in (1..=3).rev() {
        println!("{i} ...");
        thread::sleep(Duration::from_secs(1));
    }
    println!("Goodbye!");
}
```

**📄 New file: `~/my-linux/hello.py`**

```
#!/usr/bin/python3
import os
import time

print(f"Hello from Python! I am process {os.getpid()}, started by process {os.getppid()}.")
for i in range(3, 0, -1):
    print(i, "...")
    time.sleep(1)
print("Goodbye!")
```

**✅ New in your folder:** `hello.go`, `hello.rs` and `hello.py`.

## Step 5: Pack Python

The C, Go and Rust apps become one file each. For Python, we must collect what it needs. From now on, everything for the new Linux goes into one folder, called `system`. It looks exactly like the inside of the new system: `system/bin` becomes `/bin`, and so on.

This script copies three things from your Ubuntu.

**📄 New file: `~/my-linux/python.sh`**

```
#!/bin/bash
# python.sh: copy Python from Ubuntu into the folder "system"
set -e                  # stop at the first error
cd ~/my-linux

# the name of your Python, for example python3.14
V=$(/usr/bin/python3 -c 'import sys; print("python%d.%d" % sys.version_info[:2])')

# 1. the interpreter
mkdir -p system/bin system/usr/bin system/usr/lib
cp /usr/bin/$V system/usr/bin/python3
ln -sf /usr/bin/python3 system/bin/python3

# 2. its library, without the big parts that we don't need
rm -rf system/usr/lib/$V
cp -r /usr/lib/$V system/usr/lib/
cd system/usr/lib/$V
rm -rf test idlelib tkinter ensurepip config-*
find . -name __pycache__ -prune -exec rm -rf {} +
cd ~/my-linux

# 3. the C libraries that the interpreter borrows
for file in $(ldd /usr/bin/$V | grep -o '/[^ ]*'); do
    mkdir -p system$(dirname $file)
    cp -L $file system$file
done

du -sh system
```

The third step is the interesting one. The command `ldd` shows which libraries a program borrows. Look at it yourself.

**▶️ Run in the terminal:**

```
ldd /usr/bin/python3
```

You see a handful of files, for example `libc.so.6`, the C library. The last one, `ld-linux-x86-64.so.2`, is special. It is the program that loads all the others. **If only one of these files is missing, Python does not start.** This is the reason for many problems when a program works on one computer and not on another.

Now collect everything.

**▶️ Run in the terminal:**

```
bash python.sh
```

The last line shows the size of the folder. Remember that number for later.

**✅ New in your folder:** `python.sh` and `system`.

## Step 6: Build it

In Part 2, our list had one line for each file. Python has hundreds of files, so we change the plan. The list keeps only the screen, because a device cannot simply be copied. Everything else comes from the folder `system`.

**♻️ Replace the file: `~/my-linux/files.list`**

```
dir   /dev                   0755 0 0
nod   /dev/console           0600 0 0 c 5 1
```

**♻️ Replace the file: `~/my-linux/build.sh`**

```
#!/bin/bash
# build.sh: compile the programs and pack the system into initramfs.gz
set -e                  # stop at the first error
cd ~/my-linux
mkdir -p system/bin system/dev system/proc system/sys system/root

echo "1. Compiling the programs"
gcc -static -O2 -s -Wall -o system/init init.c
gcc -static -O2 -s -Wall -o system/bin/ls ls.c
gcc -static -O2 -s -Wall -o system/bin/hello hello.c
CGO_ENABLED=0 go build -ldflags="-s -w" -o system/bin/hello-go hello.go
rustc -O -C target-feature=+crt-static -C strip=symbols -o system/bin/hello-rust hello.rs
cp hello.py system/bin/hello-py
chmod +x system/bin/hello-py

echo "2. Packing the system"
(
    ./gen_init_cpio files.list
    cd system
    find . | cpio -o -H newc -R 0:0 --quiet
) | gzip > initramfs.gz

echo "Done!"
```

Each language has its own words for the same two wishes:

- **"Bring everything with you":** `-static` in C, `CGO_ENABLED=0` in Go, and `+crt-static` in Rust.
- **"Leave out the notes for the debugger":** `-s` in C, `-s -w` in Go, and `strip=symbols` in Rust. This makes the files smaller, and it makes our comparison fair.

The script then writes two archives, one after the other: the list and the folder. The kernel unpacks both.

**▶️ Run in the terminal:**

```
bash build.sh
```

## Step 7: Run all four

Our system is bigger now, and it lives completely in memory. So we give the virtual PC 512 MB with `-m 512M`. Without this option, it has only 128 MB.

**▶️ Run in the terminal:**

```
qemu-system-x86_64 -m 512M -kernel vmlinuz -initrd initramfs.gz -append quiet
```

It takes a little longer to start, because the kernel has more to unpack. Then try them, one at a time.

**⌨️ Type in Linux by Hand:**

```
ls /bin
hello
hello-go
hello-rust
hello-py
```

![The same app in Go, Rust and Python, right after the C version](images/03-four-apps.png)

*The same app in Go, Rust and Python, right after the C version*

**Four languages, one kernel, one prompt.** And your shell from Part 2 did not change for this. It says `fork` and `execv`, and the kernel does the rest.

Look at the process numbers. In my picture, `hello-go` is number 24, but the next app is number 27. What happened to 25 and 26? They are helpers of the Go runtime. It started them next to your code, and on Linux, each of them gets its own number. You did not write them, but now you can see them.

`hello-py` needs a moment before it says something. Python first has to read its library.

### A real Python, on your own Linux

You did not only pack one app. You packed the whole language.

**⌨️ Type in Linux by Hand:**

```
python3
2 ** 100
import os
os.listdir("/")
os.uname().release
open("/proc/uptime").read()
exit()
```

![Python runs on a system that you built yourself](images/04-python.png)

*Python runs on a system that you built yourself*

`os.uname()` asks the kernel for its version, and there is the name we chose in Part 1: `linux-by-hand`. The last command reads `/proc/uptime`, a file that is not on any disk. The kernel makes it up when you ask. It says for how many seconds the computer is running.

When you have played enough, switch it off.

**⌨️ Type in Linux by Hand:**

```
poweroff
```

## Which one is the smallest?

Look at the files on your Ubuntu.

**▶️ Run in the terminal:**

```
ls -lh system/bin
du -sh system/usr
```

These are the numbers on my PC:

![The size of the same app in four languages](images/05-sizes.png)

*The size of the same app in four languages*

- **C: 719 KB.** The smallest one. Almost all of it is the C library.
- **Rust: 1.4 MB.** About twice as much as C.
- **Go: 1.6 MB.** The whole runtime is in there.
- **Python: 27 MB.** The script itself has only 216 bytes. The interpreter and its library are the rest.

So even with a complete Python inside, our whole system is small. The packed file, `initramfs.gz`, has 11 MB.

But this comparison is not the whole story, because **the first Python app is expensive, and the second one is almost free.** Ten Go apps bring the Go runtime ten times. Ten Python apps share one interpreter.

So there is no winner, only a good choice for each job:

- **C** when you want to see exactly what the kernel does. That is why `init` stays in C in this series.
- **Rust** for the same kind of work, with a compiler that finds many mistakes before you run the program.
- **Go** for tools and network services. One file, easy to copy anywhere.
- **Python** for scripts that you want to change quickly, without compiling.

## If something goes wrong

- **`runtime: epollcreate failed`:** the kernel is the old one. Check the new lines in `my.config`, and run `bash build-kernel.sh`.
- **`hello-py: Exec format error`:** the kernel does not know scripts. Check `CONFIG_BINFMT_SCRIPT` in `my.config`, and that `#!` is at the very beginning of `hello.py`.
- **`hello-py: command not found`, but `ls /bin` shows it:** a confusing one! The kernel found your script, but not the interpreter in its first line, or not the file `ld-linux-x86-64.so.2` that the interpreter needs. Run `bash python.sh`, and then `bash build.sh`.
- **`error while loading shared libraries`:** one of the C libraries is missing in the folder `system`. The message tells you which one. Run the same two scripts again.

## Four things to remember

- The kernel does not know programming languages. It starts files.
- A program needs its libraries and the right kernel features. If both are there, it runs.
- Go and Rust put everything into one file. Python brings an interpreter and its library.
- **"It works on my machine" means: my machine has files that yours does not have.** Containers like Docker solve this in the same way as we did today. They pack the program together with its files.

## Your turn: write an app in your language

Write a small app, add one line to `build.sh`, and run it on your own Linux. **Tell me in the comments** which language you chose, and how big the file is. Did someone make Zig, Java or JavaScript run? I would really like to see that.

## What comes next in this series

**Keep your `~/my-linux` folder.** Until now, QEMU did a job that it does not do on a real computer: it put our kernel into memory.

- **Part 4: Boot it from a USB stick.** You will add GRUB, a real bootloader, and pack everything into one ISO file, like the one you download when you install Ubuntu.
- **Part 5: Install it on a disk,** so that your files stay.
- **Part 6: Add a splash screen,** like Ubuntu.

Cannot wait? The complete guide and all the code are free on GitHub: https://github.com/rabbicse/mehmet-linux

## 📚 The whole series

- [Part 1: Become Process Number 1](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3)
- [Part 2: A Prompt That Listens](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-2-a-prompt-that-listens-4c376f844b3a)
- Part 3: Apps in Go, Rust and Python (you are here)
- [Part 4: Boot It from a USB Stick](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-4-boot-it-from-a-usb-stick-9ee5c93b2719)
- [Part 5: Install It on a Disk](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-5-install-it-on-a-disk-3f287aa491bd)
- [Part 6: Add a Splash Screen](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-6-add-a-splash-screen-dfe1b6f77200)

## 🙌 Thanks for Reading!

This article is part of the **"Linux by Hand"** series, where we build a small, complete Linux system from scratch: from the first 512 bytes to a system that installs itself on a disk.

If you enjoyed this article, **follow me** to get Part 4, and for more content on software architecture, AI, Machine Learning, Python, Java, .NET, Golang, DevOps and CI/CD, Linux, cloud-native development and event-driven systems.

Your 👏 claps, comments, and shares help keep this knowledge flowing to the community!

## 📌 Let's Connect

💼 [LinkedIn](https://www.linkedin.com/in/mehedicse/)

💻 [GitHub](https://github.com/rabbicse)

📰 Newsletter — Stay updated with fresh content & insights

🎥 [YouTube](https://www.youtube.com/@TechWithMehediHasan) — Tutorials & architecture deep dives

💬 **Have feedback, questions, or topic suggestions?** Drop a comment — I'd love to hear from you.

🚀 **Let's keep building, one small program at a time!**
