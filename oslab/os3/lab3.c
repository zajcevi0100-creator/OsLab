#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/ktime.h>
#include <linux/version.h>

static struct proc_dir_entry *proc_file;

static ssize_t procfile_read(struct file *file, char __user *buf, size_t len, loff_t *offset) {
	char message[64];
	size_t message_length;
	size_t to_copy;
	unsigned long long uptime;

	uptime = ktime_get_seconds();

	message_length = scnprintf(message, sizeof(message), "Время работы: %llu секунд\n", uptime);

	if (*offset >= message_length)
		return 0;

	to_copy = min(len, message_length - (size_t)*offset);

	if (copy_to_user(buf, message + *offset, to_copy))
		return -EFAULT;

	*offset += to_copy;

	return to_copy;
}
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 6, 0)
static const struct proc_ops proc_file_ops = {
	.proc_read = procfile_read,
};
#else
static const struct file_operations proc_file_ops = {
	.owner = THIS_MODULE,
	.read = procfile_read,
};
#endif
static int __init tsulab_init(void) {
	proc_file = proc_create("tsulab", 0644, NULL, &proc_file_ops);

	if (proc_file == NULL) {
	    pr_err("Не удалось создать файл /proc/tsulab\n");
	    return -ENOMEM;
	}

	pr_info("Welcome to the Tomsk State University\n");

	return 0;
}

static void __exit tsulab_exit(void) {
	proc_remove(proc_file);

	pr_info("Tomsk State University forever!\n");
}
module_init(tsulab_init);
module_exit(tsulab_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Evanas");
MODULE_DESCRIPTION("Лаба 3");
