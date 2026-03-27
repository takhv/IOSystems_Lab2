#include <linux/module.h>
#include <linux/version.h>
#include <linux/kernel.h>
#include <linux/types.h>
#include <linux/kdev_t.h>
#include <linux/fs.h>
#include <linux/device.h>
#include <linux/cdev.h>

#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/string.h>

#define HISTORY_CAP 1024

static int space_history[HISTORY_CAP];
static size_t space_history_len;
static DEFINE_MUTEX(history_lock);

static dev_t first;
static struct cdev c_dev; 
static struct class *cl;

static int my_open(struct inode *i, struct file *f)
{
  printk(KERN_INFO "Driver: open()\n");
  return 0;
}

static int my_close(struct inode *i, struct file *f)
{
  printk(KERN_INFO "Driver: close()\n");
  return 0;
}

static ssize_t my_read(struct file *f, char __user *buf, size_t len, loff_t *off)
{
  char *out;
  size_t out_size;
  size_t i;
  size_t pos = 0;
  size_t to_copy;
  printk(KERN_INFO "Driver: read()\n");

  out_size = HISTORY_CAP * 12 + 1;
  out = kmalloc(out_size, GFP_KERNEL);
  if (!out)
    return -ENOMEM;

  mutex_lock(&history_lock);
  for (i = 0; i < space_history_len; i++) {
    pos += scnprintf(out + pos, out_size - pos, "Space used: %d\n", space_history[i]);
  }
  mutex_unlock(&history_lock);

  if (*off >= pos) {
    kfree(out);
    return 0;
  }

  to_copy = min(len, pos - (size_t)*off);
  if (copy_to_user(buf, out + *off, to_copy))
    {
      kfree(out);
      return -EFAULT;
    }
  *off += to_copy;
  kfree(out);
  return to_copy;
}

static ssize_t my_write(struct file *f, const char __user *buf,  size_t len, loff_t *off)
{
  char *kbuf;
  size_t i;
  int spaces = 0;
  if (len == 0)
    return 0;

  kbuf = kmalloc(len, GFP_KERNEL);
  if (!kbuf)
    return -ENOMEM;

  if (copy_from_user(kbuf, buf, len))
    {
      kfree(kbuf);
      return -EFAULT;
    }

  mutex_lock(&history_lock);
  for (i = 0; i < len; i++)
    {
      if (kbuf[i] == ' ')
        spaces++;
    }
  if (space_history_len < HISTORY_CAP) {
    space_history[space_history_len++] = spaces;
  } else {
    memmove(space_history, space_history + 1, (HISTORY_CAP - 1) * sizeof(space_history[0]));
    space_history[HISTORY_CAP - 1] = spaces;
  }
  mutex_unlock(&history_lock);

  kfree(kbuf);
  printk(KERN_INFO "Driver: write() - spaces found: %d\n", spaces);
  return len;
}

static struct file_operations mychdev_fops =
{
  .owner = THIS_MODULE,
  .open = my_open,
  .release = my_close,
  .read = my_read,
  .write = my_write
};
 
static int __init ch_drv_init(void)
{
    printk(KERN_INFO "Hello!\n");
    if (alloc_chrdev_region(&first, 0, 1, "ch_dev") < 0)
	  {
		return -1;
	  }
    if ((cl = class_create(THIS_MODULE, "chardrv")) == NULL)
	  {
		unregister_chrdev_region(first, 1);
		return -1;
	  }
    if (device_create(cl, NULL, first, NULL, "mychdev") == NULL)
	  {
		class_destroy(cl);
		unregister_chrdev_region(first, 1);
		return -1;
	  }
    cdev_init(&c_dev, &mychdev_fops);
    if (cdev_add(&c_dev, first, 1) == -1)
	  {
		device_destroy(cl, first);
		class_destroy(cl);
		unregister_chrdev_region(first, 1);
		return -1;
	  }
    return 0;
}
 
static void __exit ch_drv_exit(void)
{
    cdev_del(&c_dev);
    device_destroy(cl, first);
    class_destroy(cl);
    unregister_chrdev_region(first, 1);
    printk(KERN_INFO "Bye!!!\n");
}
 
module_init(ch_drv_init);
module_exit(ch_drv_exit);
 
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Author");
MODULE_DESCRIPTION("The first kernel module");

