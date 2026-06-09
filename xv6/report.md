make clean
make qemu
# Inside xv6:
$ readcount

# Test FCFS
make clean
make qemu SCHEDULER=FCFS
$ <run test programs>

# Test CFS
make clean
make qemu SCHEDULER=CFS
$ <run test programs>

# Test MLFQ
make clean
make qemu SCHEDULER=MLFQ
$ <run test programs>

# Create CPU-bound test program
$ cpubound &  # Run in background
$ cpubound &
$ cpubound &
# Observe scheduling behavior with Ctrl-P (procdump)
```

**CFS Output Example:**
```
[Scheduler Tick]
PID: 3 | vRuntime: 200
PID: 4 | vRuntime: 150
PID: 5 | vRuntime: 180
--> Scheduling PID 4 (lowest vRuntime)





xv6 Scheduler and System Call Implementation Report

This report describes how I implemented the getreadcount system call, the First Come First Serve (FCFS) scheduler, the Completely Fair Scheduler (CFS), and as a bonus, the Multi-level Feedback Queue (MLFQ) scheduler in xv6.

Part A: getreadcount System Call:-
Implementation;

To keep track of how many bytes have been read system-wide, I introduced a global counter. This was declared in sysfile.c as an unsigned integer, along with a spinlock to protect it when multiple CPUs are accessing it. The lock is initialized inside fileinit().

In the sys_read() function, whenever a file read is successful, I add the number of bytes read to the global counter inside a critical section protected by the lock. Since the counter is unsigned, it automatically wraps around on overflow, which meets the assignment’s requirement.

I then added a new system call getreadcount() in sysproc.c. This system call simply returns the current value of the global counter. To wire it up, I updated the syscall table, added the prototype to defs.h, and created the corresponding entries in syscall.h, usys.S, and user.h.

User Program:-

I wrote a user program readcount.c to test the call. It first prints the counter, then reads 100 bytes from README, and prints the counter again. The difference between the two readings should match the number of bytes actually read.

Part B: Scheduler Implementation;-

To allow multiple schedulers, I modified the Makefile so that a flag like -DFCFS or -DCFS can be passed during compilation. The scheduler logic is separated using preprocessor directives in proc.c and trap.c. I also had to add some new fields to the proc structure in proc.h to support each scheduler.

FCFS Scheduler;-

For FCFS, I added a creation_time field in the process structure. This is set when the process is allocated. The scheduler then picks the runnable process with the earliest creation time. Because of the way xv6 handles timer interrupts, my FCFS version is still technically preemptive, meaning processes can yield and the scheduler can run again. A strictly non-preemptive FCFS would require disabling timer-based yields, which I didn’t do.

Completely Fair Scheduler (CFS);-

CFS required more changes. Each process now has fields like nice, weight, vruntime, and counters for time slices. I used a Linux-inspired weight table to map nice values to weights. When a process is created, its vruntime is initialized to the minimum vruntime in the system, to avoid starving it.

The vruntime is updated every timer tick, based on the process’s weight. Heavier (higher priority) processes increase vruntime slowly, and lighter processes increase it quickly. The scheduler always picks the runnable process with the smallest vruntime. To calculate how long a process should run, I divided a target latency (48 ticks) by the number of runnable processes, with a minimum slice of 3 ticks. Each process runs until its slice is used up, then yields.

MLFQ Scheduler (Bonus);-

For MLFQ, I added priority levels and per-queue tick counters to the process structure. Every process starts at the top queue (Q0). The time quantum grows as you go down the queues: Q0 has 1 tick, Q1 has 4, Q2 has 8, and Q3 has 16. The scheduler always picks from the highest non-empty queue first. If a process uses up its time slice, it gets demoted. If it voluntarily sleeps (like waiting for I/O), its tick counter is reset but it stays in the same queue. In the lowest queue, processes are round-robined without further demotion.

To prevent starvation, I added a global boost timer. After 48 ticks, all processes are boosted back to Q0, so interactive tasks always get a chance to run quickly.

Performance Comparison:-

From theory and expected behavior, the schedulers behave quite differently:

Round Robin (default) is fair because everyone gets the same time slice, but it’s not particularly efficient for short jobs.

FCFS performs poorly in most mixed workloads. If a long job arrives first, shorter or interactive jobs end up waiting a long time, which is known as the convoy effect.

CFS balances CPU usage according to weight, so no process is starved and responsiveness is good. It gives a sense of fairness because the CPU is shared in proportion.

MLFQ favors short and interactive jobs. They stay in higher queues and get CPU quickly, while CPU-heavy jobs drift down. The periodic priority boost makes sure no process is left behind.