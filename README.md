# Linux Kernel Module: VMA + Thread + Memory Inspector

## Overview

This project implements an advanced Linux Kernel Module (LKM) that provides **deep introspection of a process’s memory and threads** using a sysfs interface.

It allows inspection of:
- Virtual Memory Areas (VMAs)
- Heap and stack regions
- Per-thread stack and CPU usage
- Resident memory (RSS)
- Aggregated VMA statistics

All data is exposed via:

```
/sys/kernel/lkp_vma_stats/
```

---

## Features Implemented

- VMA statistics:
  - Count
  - Total size
  - Average size
  - Minimum and maximum VMA
- VMA filtering:
  - `all`
  - `heap`
  - `stack`
  - `code`
  - `shared`
- Per-thread inspection:
  - Thread ID (TID)
  - Stack start and end addresses
  - RSS (Resident Set Size)
  - CPU usage (user + system jiffies)
- Heap inspection:
  - Program break (`brk`)
- Sysfs interface for runtime control
- Kernel version compatibility (4.x → 6.x)
- Safe access using kernel APIs

---

## Sysfs Interface

After loading the module:

```
/sys/kernel/lkp_vma_stats/
```

### Available Files

| File | Type | Description |
|------|------|------------|
| inspect | Read | Full process memory + thread report |
| pid | Read/Write | Target process PID |
| vma_filter | Write | Filter VMA type |

---

## How It Works

### Target Process Selection

```bash
echo 1234 | sudo tee /sys/kernel/lkp_vma_stats/pid
```

- Updates the process to inspect
- Default PID = 1

---

### VMA Filtering

```bash
echo "heap" | sudo tee /sys/kernel/lkp_vma_stats/vma_filter
```

Supported filters:

- `all` → All VMAs
- `heap` → Heap region (`brk`)
- `stack` → Stack regions
- `code` → Executable regions
- `shared` → Shared memory regions

---

### Inspect Process

```bash
cat /sys/kernel/lkp_vma_stats/inspect
```

---

## Output Breakdown

### VMA Statistics

```
--- VMA Stats ---
Count=10, Total=2048 KB, Avg=204 KB, Min=4 KB, Max=1024 KB
```

- Iterates over `mm->mmap`
- Filters based on selected type
- Computes size using:
  ```c
  vma->vm_end - vma->vm_start
  ```

---

### Thread Information

```
--- Threads ---
Thread: bash [TID=1234], Stack: 0x...-0x..., RSS=512 KB, CPU jiffies=12345
```

Includes:
- Thread name
- TID
- Stack address range
- RSS (via `get_mm_rss`)
- CPU time (utime + stime)

---

### Heap Info

```
--- Heap Info ---
Program break: 0x55ab...
```

- Displays `mm->brk`

---

## Build Instructions

### Clean and Compile

```bash
make clean
make
```

---

### Sign the Module (Required for Secure Boot)

```bash
sudo /usr/src/linux-headers-$(uname -r)/scripts/sign-file sha256 \
~/kernel_keys/MOK.key ~/kernel_keys/MOK.crt lkp_vma_stats.ko
```

---

## Load and Use

### Insert Module

```bash
sudo insmod lkp_vma_stats.ko
```

---

### Initial Inspection

```bash
cat /sys/kernel/lkp_vma_stats/inspect
```

---

### Change PID

```bash
sudo sh -c 'echo 1234 > /sys/kernel/lkp_vma_stats/pid'
```

---

### Apply VMA Filter

```bash
echo "heap" | sudo tee /sys/kernel/lkp_vma_stats/vma_filter
```

---

### Re-check Output

```bash
cat /sys/kernel/lkp_vma_stats/inspect
```

---

### List Processes (for PID reference)

```bash
ps -e | head -20
```

---

### Reset to PID 1

```bash
sudo sh -c 'echo 1 > /sys/kernel/lkp_vma_stats/pid'
cat /sys/kernel/lkp_vma_stats/inspect
```

---

## Verify Module

```bash
lsmod | grep lkp_vma_stats
```

---

## Remove Module

```bash
sudo rmmod lkp_vma_stats
```

---

## Internal Design

### VMA Traversal

```c
for (vma = mm->mmap; vma; vma = vma->vm_next)
```

- Walks all VMAs
- Applies filter logic
- Computes statistics

---

### Thread Iteration

```c
do_each_thread(task, thread) { ... } while_each_thread(task, thread);
```

- Iterates all threads of a process
- Extracts stack and CPU data

---

### RSS Calculation

```c
get_mm_rss(thread->mm) << (PAGE_SHIFT - 10)
```

- Converts pages to KB

---

## Learning Outcomes

This module helps students understand:

- Process memory layout (VMA, heap, stack)
- Kernel structures:
  - `task_struct`
  - `mm_struct`
  - `vm_area_struct`
- Thread management in Linux kernel
- Sysfs interface design
- Kernel memory inspection techniques
- Version-safe kernel programming
- CPU accounting using jiffies

---

## Notes

- Designed for educational and debugging purposes
- Safe read-only inspection (no modification of process memory)
- Works across multiple kernel versions

---

## Future Enhancements

- Add per-VMA detailed listing
- Export data in structured format (JSON-like)
- Add per-thread scheduling info
- Integrate with user-space visualization tools
- Add memory fragmentation insights


