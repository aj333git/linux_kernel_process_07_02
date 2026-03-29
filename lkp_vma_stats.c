// File: lkp_vma_stats.c
#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/sched.h>
#include <linux/mm.h>
#include <linux/pid.h>
#include <linux/fs.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/sched/signal.h>
#include <linux/version.h>
#include <linux/limits.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Kernel Mastery");
MODULE_DESCRIPTION("Enhanced Unified VMA + Thread + Stack + Heap + Stats Inspector");
MODULE_VERSION("2.1");

// ----- Parameters -----
static int target_pid = 1;
module_param(target_pid, int, 0644);
MODULE_PARM_DESC(target_pid, "Target Process PID");

static char vma_filter[16] = "all";
module_param_string(vma_filter, vma_filter, sizeof(vma_filter), 0644);
MODULE_PARM_DESC(vma_filter, "VMA filter: all, heap, stack, code, shared");

// ----- Sysfs -----
static struct kobject *kobj;

// ----- Helpers -----
static unsigned long get_vma_size(struct vm_area_struct *vma)
{
    return (vma->vm_end - vma->vm_start);
}

static bool vma_matches_filter(struct vm_area_struct *vma, struct mm_struct *mm)
{
    if (strcmp(vma_filter, "all") == 0)
        return true;
    if (strcmp(vma_filter, "heap") == 0 &&
        mm && vma->vm_start >= mm->start_brk && vma->vm_end <= mm->brk)
        return true;
    if (strcmp(vma_filter, "stack") == 0 && (vma->vm_flags & VM_STACK))
        return true;
    if (strcmp(vma_filter, "code") == 0 && (vma->vm_flags & VM_EXEC))
        return true;
    if (strcmp(vma_filter, "shared") == 0 && (vma->vm_flags & VM_SHARED))
        return true;
    return false;
}

// ----- Inspect process -----
static void inspect_process(struct task_struct *task, char *buf, size_t bufsize)
{
    struct mm_struct *mm;
    struct vm_area_struct *vma;
    struct task_struct *thread;
    int len = 0;
    unsigned long total_vma = 0, min_vma = ULONG_MAX, max_vma = 0;
    int vma_count = 0;

    if (!task)
        return;

    len += scnprintf(buf + len, bufsize - len, "=== Inspecting %s [PID=%d] ===\n", task->comm, task->pid);

    mm = task->mm;
    if (!mm) {
        len += scnprintf(buf + len, bufsize - len, "No memory info for kernel thread or exited process.\n");
        return;
    }

    // ----- VMA Stats -----
    for (vma = mm->mmap; vma; vma = vma->vm_next) {
        unsigned long size;
        if (!vma_matches_filter(vma, mm))
            continue;
        size = get_vma_size(vma);
        total_vma += size;
        if (size < min_vma)
            min_vma = size;
        if (size > max_vma)
            max_vma = size;
        vma_count++;
    }

    len += scnprintf(buf + len, bufsize - len,
                     "--- VMA Stats ---\nCount=%d, Total=%lu KB, Avg=%lu KB, Min=%lu KB, Max=%lu KB\n",
                     vma_count,
                     total_vma >> 10,
                     vma_count ? (total_vma >> 10) / vma_count : 0,
                     min_vma == ULONG_MAX ? 0 : min_vma >> 10,
                     max_vma >> 10);

    // ----- Threads & Stacks -----
    len += scnprintf(buf + len, bufsize - len, "--- Threads ---\n");
    do_each_thread(task, thread) {
        unsigned long stack_start = (unsigned long)thread->stack;
        unsigned long stack_end = stack_start + THREAD_SIZE;
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 0, 0)
        unsigned long cpu_jiffies = thread->utime + thread->stime;
#else
        unsigned long cpu_jiffies = cputime_to_usecs(thread->utime + thread->stime);
#endif
        unsigned long rss_kb = thread->mm ? (get_mm_rss(thread->mm) << (PAGE_SHIFT - 10)) : 0;

        len += scnprintf(buf + len, bufsize - len,
                         "Thread: %s [TID=%d], Stack: 0x%lx-0x%lx, RSS=%lu KB, CPU jiffies=%lu\n",
                         thread->comm, thread->pid, stack_start, stack_end, rss_kb, cpu_jiffies);
    } while_each_thread(task, thread);

    // ----- Heap -----
    len += scnprintf(buf + len, bufsize - len, "--- Heap Info ---\nProgram break: 0x%lx\n", mm->brk);
}

// ----- Sysfs show/store -----
#define BUF_SIZE 8192
static char inspect_buf[BUF_SIZE];

static ssize_t inspect_show(struct kobject *kobj,
                            struct kobj_attribute *attr,
                            char *buf)
{
    struct pid *pid_struct = find_get_pid(target_pid);
    struct task_struct *task = pid_struct ? pid_task(pid_struct, PIDTYPE_PID) : NULL;
    if (!task)
        return scnprintf(buf, PAGE_SIZE, "Cannot find PID %d\n", target_pid);

    inspect_process(task, inspect_buf, BUF_SIZE);
    return scnprintf(buf, PAGE_SIZE, "%s", inspect_buf);
}

static ssize_t pid_show(struct kobject *kobj,
                        struct kobj_attribute *attr,
                        char *buf)
{
    return scnprintf(buf, PAGE_SIZE, "%d\n", target_pid);
}

static ssize_t pid_store(struct kobject *kobj,
                         struct kobj_attribute *attr,
                         const char *buf, size_t count)
{
    kstrtoint(buf, 10, &target_pid);
    return count;
}

static ssize_t vma_filter_store(struct kobject *kobj,
                                struct kobj_attribute *attr,
                                const char *buf, size_t count)
{
    strncpy(vma_filter, buf, sizeof(vma_filter) - 1);
    vma_filter[sizeof(vma_filter) - 1] = '\0';
    vma_filter[strcspn(vma_filter, "\n")] = '\0'; // remove newline
    return count;
}

// ----- Attributes -----
static struct kobj_attribute inspect_attr      = __ATTR_RO(inspect);
static struct kobj_attribute pid_attr          = __ATTR_RW(pid);
static struct kobj_attribute vma_filter_attr   = __ATTR_WO(vma_filter);

static struct attribute *attrs[] = {
    &inspect_attr.attr,
    &pid_attr.attr,
    &vma_filter_attr.attr,
    NULL,
};

static struct attribute_group attr_group = {
    .attrs = attrs,
};

// ----- Module init/exit -----
static int __init lkp_vma_stats_init(void)
{
    kobj = kobject_create_and_add("lkp_vma_stats", kernel_kobj);
    if (!kobj)
        return -ENOMEM;
    if (sysfs_create_group(kobj, &attr_group)) {
        kobject_put(kobj);
        return -ENOMEM;
    }
    pr_info("lkp_vma_stats module loaded\n");
    return 0;
}

static void __exit lkp_vma_stats_exit(void)
{
    kobject_put(kobj);
    pr_info("lkp_vma_stats module unloaded\n");
}

module_init(lkp_vma_stats_init);
module_exit(lkp_vma_stats_exit);
