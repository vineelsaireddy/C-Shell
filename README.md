# POSIX-Compliant-Unix-Shell

This repository contains three independent operating systems and systems programming projects: 
1. **Shell**: A custom POSIX-compliant UNIX shell implemented in C.
2. **Networking**: A reliable UDP-based file transfer protocol with a bi-directional chat system.
3. **xv6**: Kernel modifications to the xv6-riscv architecture, adding new system calls and custom process scheduling algorithms.

---

## 1. Shell

A custom-built C shell that supports external commands, core intrinsics, job control, signals, piping, and I/O redirection.

### Features
* **Intrinsic Commands**: Implements built-in features such as `hop` (directory navigation, including `hop -`), `reveal` (similar to `ls` with flags like `-a`), and `log` (persisted command history without duplicate repeats, and `log execute <id>`).
* **External Commands**: Supports the execution of standard UNIX binaries (e.g., `pwd`, `sleep`, `echo`).
* **Execution Management**: 
  * Execute sequential commands separated by `;`.
  * Push jobs to the background with `&`, including asynchronous completion notices.
* **Redirection & Pipelining**: 
  * I/O redirection using `<`, `>`, and `>>`.
  * Support for chained commands using sequential piping (`|`).
* **Job Control & Signals**:
  * Track processes using `activities` to see Running and Stopped jobs.
  * Adjust job execution states with `fg` (foreground) and `bg` (background).
  * Seamless Signal handling: Use **Ctrl-Z** (`SIGTSTP`) to pause foreground jobs, **Ctrl-C** (`SIGINT`) to kill foreground jobs, and **Ctrl-D** (`EOF`) for graceful shell logout.

### How to Run
```bash
cd shell
make
./shell.out
```

---

## 2. Networking (Reliable UDP & Chat)

A customized networking component demonstrating both stateful TCP-like data reliability over connectionless UDP, as well as an interactive concurrent chat room.

### Features
* **Reliable File Transfer over UDP (RUDP)**:
  * Overcomes data corruption/loss by using a **Sliding Window Protocol** and **Timeouts/Retransmissions**.
  * Reconstructs out-of-order packets and dynamically ignores duplicated packets.
  * Verifies data integrity upon reception via an MD5 checksum trace.
* **Loss Simulation**: Includes the ability to artificially drop packets (`loss_probability`) to test protocol resilience.
* **Bi-directional Chat Mode**: Utilizes `select()` to multiplex Standard I/O with Socket I/O asynchronously. Permits interactive chat between Server and Client with graceful four-way teardown upon disconnection.

### How to Run
First, compile the programs:
```bash
cd networking
make
```

**Run File Transfer:**
*Server Terminal (with optional simulated packet loss):*
```bash
./server 8000 [loss_probability]
```
*Client Terminal:*
```bash
./client 127.0.0.1 8000 <input_file> <output_file>
```

**Run Chat Mode:**
*Server Terminal:*
```bash
./server 8000 --chat
```
*Client Terminal:*
```bash
./client 127.0.0.1 8000 --chat
```

---

## 3. xv6 Kernel Modifications

Direct functional enhancements to the educational xv6-riscv operating system kernel.

### Features
* **`getreadcount` System Call**: Introduces a system-wide tracking mechanism (protected by spinlocks) capable of yielding the cumulative bytes read (via `sys_read`) directly to userspace tools. Tested via the `readcount` user program.
* **Custom Schedulers**: Replaces the default Round Robin scheduler on-demand during boot up.
  * **FCFS (First Come First Serve)**: Schedules the oldest spawned runnable process.
  * **CFS (Completely Fair Scheduler)**: Assigns configurable dynamic CPU timeslices utilizing calculated `vruntime` tracked alongside a process's static prioriy `weight` (via Linux-inspired `nice` level tuning). 
  * **MLFQ (Multi-level Feedback Queue)**: 4 configurable process priority levels, progressively larger allotted time quantums tracking queues `Q0` to `Q3`. Operates CPU-bound demotion rules and enforces absolute aging / global priority boosting strictly to prevent process starvation. 

### How to Run
You can boot xv6 using the default RR scheduler or compile with a preferred custom scheduling system. 

```bash
cd xv6
make clean
make qemu SCHEDULER=[FCFS / CFS / MLFQ]
```
*Within the QEMU xv6 terminal instance, test the metrics:*
```bash
$ readcount
$ <test_programs>
```