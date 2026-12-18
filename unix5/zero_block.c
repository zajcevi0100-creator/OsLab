#include <linux/module.h>
#include <linux/init.h>
#include <linux/blkdev.h>
#include <linux/bio.h>
#include <linux/highmem.h>
#include <linux/numa.h>
#include <linux/err.h>
#include <linux/string.h>
#include <asm/cacheflush.h>

#define DEVICE_NAME "zero_block"
#define DEVICE_SIZE (16 * 1024 * 1024)
#define ZERO_SECTOR_SIZE 512

static int device_major;
static struct gendisk *zero_disk;

static void zero_submit_bio(struct bio *bio)
{
    struct bio_vec bvec;
    struct bvec_iter iter;
    void *buffer;

    if (bio_op(bio) != REQ_OP_READ) {
        bio_io_error(bio);
        return;
    }

    bio_for_each_segment(bvec, bio, iter) {
        buffer = bvec_kmap_local(&bvec);

        memset(buffer, 0, bvec.bv_len);

        kunmap_local(buffer);
        flush_dcache_page(bvec.bv_page);
    }

    bio_endio(bio);
}

static const struct block_device_operations zero_fops = {
    .owner = THIS_MODULE,
    .submit_bio = zero_submit_bio,
};

static int __init zero_init(void)
{
    struct queue_limits limits = {
        .features = BLK_FEAT_SYNCHRONOUS,
    };

    int ret;

    device_major = register_blkdev(0, DEVICE_NAME);

    if (device_major < 0) {
        pr_err("zero_block: ошибка регистрации устройства\n");
        return device_major;
    }

    zero_disk = blk_alloc_disk(&limits, NUMA_NO_NODE);

    if (IS_ERR(zero_disk)) {
        unregister_blkdev(device_major, DEVICE_NAME);
        return PTR_ERR(zero_disk);
    }

    zero_disk->major = device_major;
    zero_disk->first_minor = 0;
    zero_disk->minors = 1;
    zero_disk->fops = &zero_fops;

    strscpy(zero_disk->disk_name, DEVICE_NAME,
            sizeof(zero_disk->disk_name));

    set_capacity(zero_disk, DEVICE_SIZE / ZERO_SECTOR_SIZE);

    set_disk_ro(zero_disk, true);

    ret = add_disk(zero_disk);

    if (ret) {
        put_disk(zero_disk);
        unregister_blkdev(device_major, DEVICE_NAME);
        return ret;
    }

    pr_info("zero_block: устройство загружено, major = %d\n",
            device_major);

    return 0;
}

static void __exit zero_exit(void)
{
    del_gendisk(zero_disk);
    put_disk(zero_disk);

    unregister_blkdev(device_major, DEVICE_NAME);

    pr_info("zero_block: устройство выгружено\n");
}

module_init(zero_init);
module_exit(zero_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Зайцев Иван 932423");
MODULE_DESCRIPTION("Блочное устройство, возвращающее нулевые байты");
