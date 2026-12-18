/* NIC-Tiros — the unit's disk: FAT on the SD NAND or Able's card, mounted at /SD:; the record's
 * files written block by block (MUF's 512 B), each in its room taken whole at its start, cut after
 * its end, and a file never ended cut at the next start (RECORD.md, *The room and the mirror*);
 * PARAMS.TXT read at a start and written back (SETTINGS.md, *Kept in the unit*); TIROS.SET read
 * from the disk's root, kept, deleted (RADIO.md, *The key*), and TIROS.RST, which asks for the
 * factory settings (hamilton/README.md); BOOT.LOG, the boot log as text,
 * written anew at every start (BOOTLOG.md). */
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <ff.h>
#include <zephyr/fs/fs.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/storage/disk_access.h>
#include <zephyr/sys/util.h>
#include "glue.h"
#include "bootnames.h"
#include "unit.h"
#include "crc32.h"
#include "record.h"

static FATFS fat;
static struct fs_mount_t mp = { .type = FS_FATFS, .fs_data = &fat, .mnt_point = "/SD:" };
static struct fs_file_t file;
static int open_now;

int files_card(void)
{
	/* SPI00, the slot and the disk set up at the first start, in this order, their init
	 * deferred in the devicetree so that the chip select is not held high into the memory
	 * before its regulator is on (PARTS.md, The power tree); -EALREADY after */
	(void)device_init(DEVICE_DT_GET(DT_NODELABEL(spi00)));
	(void)device_init(DEVICE_DT_GET(DT_NODELABEL(sdhc0)));
	(void)device_init(DEVICE_DT_GET(DT_CHILD(DT_NODELABEL(sdhc0), mmc)));
	return disk_access_ioctl("SD", DISK_IOCTL_CTRL_INIT, NULL);
}

/* The disk's layer counts its starts — the mount's as well — and lets the card go only at the
 * last: by force here, so that the next files_card starts the card anew. */
int files_card_off(void)
{
	bool force = true;

	return disk_access_ioctl("SD", DISK_IOCTL_CTRL_DEINIT, &force);
}

int files_mount(void)
{
	struct fs_statvfs v;
	int e = fs_mount(&mp);

	return e ? e : fs_statvfs("/SD:", &v);
}

int files_unmount(void)
{
	return fs_unmount(&mp);
}

/* TIROS.RST, whatever it holds: the factory settings asked for. Deleted first — a file that
 * could not be deleted would ask again at every start. */
int files_tiros_rst(void)
{
	struct fs_dirent e;

	return !fs_stat("/SD:/TIROS.RST", &e) && !fs_unlink("/SD:/TIROS.RST");
}

int files_tiros_set(struct keep *k)
{
	struct fs_file_t f;
	char text[200];
	ssize_t n;
	fs_file_t_init(&f);
	if (fs_open(&f, "/SD:/TIROS.SET", FS_O_READ)) {
		return 0;
	}
	n = fs_read(&f, text, sizeof(text) - 1);
	fs_close(&f);
	if (n <= 0 || tiros_set_parse(text, (size_t)n, &k->set, k->key, &k->number)) {
		return -1;                       /* refused: its light red 2 s, the file left */
	}
	store_set(k);
	fs_unlink("/SD:/TIROS.SET");
	return 1;
}

/* PARAMS.TXT: a file changed since the unit wrote it taken whole or not at all, then the table held
 * written back — under a line that says why, when refused — so the file is the unit's table. */
int files_params(struct settings *s)
{
	static char text[SETTINGS_FILE_MAX + 1], out[1200];   /* a byte more tells a file too long */
	struct fs_file_t f;
	ssize_t n = -1;
	size_t on;
	int r;

	fs_file_t_init(&f);
	if (!fs_open(&f, "/SD:/PARAMS.TXT", FS_O_READ)) {
		n = fs_read(&f, text, sizeof(text));
		fs_close(&f);
	}
	r = settings_file(s, n >= 0 ? text : NULL, n > 0 ? (size_t)n : 0, store_params_crc(), out, sizeof(out), &on);
	if (on && (n != (ssize_t)on || memcmp(text, out, on))) {
		fs_file_t_init(&f);
		if (!fs_open(&f, "/SD:/PARAMS.TXT", FS_O_CREATE | FS_O_WRITE | FS_O_TRUNC)) {
			if (fs_write(&f, out, on) == (ssize_t)on) {
				store_params(crc32_update(0, out, on));
			}
			fs_close(&f);
		}
	} else if (on && crc32_update(0, out, on) != store_params_crc()) {
		store_params(crc32_update(0, out, on));
	}
	return r;
}

/* The room: a sixteenth of the disk, no more than is free, under MUF's 2 GiB; in blocks. */
uint32_t files_room(void)
{
	struct fs_statvfs st;
	uint64_t all, free, room;

	if (fs_statvfs("/SD:", &st)) {
		return 0;
	}
	all = (uint64_t)st.f_blocks * st.f_frsize;
	free = (uint64_t)st.f_bfree * st.f_frsize;
	room = MIN(MIN(all / 16, free), 0x7FFFFFFFull) / MUF_BLOCK;
	return (uint32_t)room;
}

/* A new file, its room taken whole: one contiguous run if the disk has one, else the clusters as
 * they come — FatFs's own calls, as Zephyr's seek refuses to pass the end and its truncate fills
 * the growth a byte at a time. No data written; the writing stands at the start. */
int files_open(const char *name, uint32_t room)
{
	char path[40];
	FIL *fp;

	snprintf(path, sizeof(path), "/SD:/%s", name);
	fs_file_t_init(&file);
	if (fs_open(&file, path, FS_O_CREATE | FS_O_RDWR | FS_O_TRUNC)) {
		return -1;
	}
	open_now = 1;
	fp = file.filep;
	if (room && f_expand(fp, (FSIZE_t)room * MUF_BLOCK, 1) != FR_OK &&
	    (f_lseek(fp, (FSIZE_t)room * MUF_BLOCK) != FR_OK || f_tell(fp) != (FSIZE_t)room * MUF_BLOCK)) {
		files_close();
		return -1;
	}
	return f_lseek(fp, 0) == FR_OK ? 0 : -1;
}

/* a block at its place in a file, and the writing back where it stood */
static int put_at(struct fs_file_t *f, uint32_t index, const uint8_t b[MUF_BLOCK])
{
	off_t here = fs_tell(f);

	return fs_seek(f, (off_t)index * MUF_BLOCK, FS_SEEK_SET) || fs_write(f, b, MUF_BLOCK) != MUF_BLOCK ||
	       fs_seek(f, here, FS_SEEK_SET) ? -1 : 0;
}

static int read_at(void *ctx, uint32_t index, uint8_t b[MUF_BLOCK])
{
	boot_feed();             /* a long record read back at a start: the watchdog fed as it goes */
	return fs_seek(ctx, (off_t)index * MUF_BLOCK, FS_SEEK_SET) || fs_read(ctx, b, MUF_BLOCK) != MUF_BLOCK ? -1 : 0;
}

/* the head's mirror copied from `from` to `to`, the file cut after it */
static int cut_at(struct fs_file_t *f, uint32_t from, uint32_t to, uint32_t heads)
{
	uint8_t b[MUF_BLOCK];

	for (uint32_t k = 0; k < heads && from != to; k++) {
		if (read_at(f, from + k, b) || put_at(f, to + k, b)) {
			return -1;
		}
	}
	return fs_truncate(f, (off_t)(to + heads) * MUF_BLOCK) || fs_sync(f) ? -1 : 0;
}

int files_place(void *ctx, uint32_t index, const uint8_t b[MUF_BLOCK])
{
	(void)ctx;
	return open_now ? put_at(&file, index, b) : -1;
}

int files_cut(uint32_t from, uint32_t to, uint32_t heads)
{
	return open_now ? cut_at(&file, from, to, heads) : -1;
}

static int boot_put(void *ctx, const char *line, size_t len)
{
	return fs_write(ctx, line, len) == (ssize_t)len ? 0 : -1;
}

/* BOOT.LOG written anew from n records, the newest first — the newest this start, still running:
 * a start a line, the oldest first. Returns the lines written, -1 on an error. */
int files_boot_log(const uint8_t *recs, unsigned n)
{
	struct fs_file_t f;
	int lines;

	fs_file_t_init(&f);
	if (fs_open(&f, "/SD:/BOOT.LOG", FS_O_CREATE | FS_O_WRITE | FS_O_TRUNC)) {
		return -1;
	}
	lines = hamilton_boot_text(recs, n, true, boot_put, &f);
	return fs_close(&f) ? -1 : lines;
}

/* At a start: every record on the disk's root that was never ended, cut after its last whole
 * block. Returns the files cut, -1 on an error. */
int files_sweep(void)
{
	struct fs_dir_t dir;
	struct fs_dirent e;
	int n = 0;

	fs_dir_t_init(&dir);
	if (fs_opendir(&dir, "/SD:")) {
		return -1;
	}
	while (!fs_readdir(&dir, &e) && e.name[0]) {
		size_t len = strlen(e.name);
		uint32_t blocks = (uint32_t)(e.size / MUF_BLOCK), heads, keep;
		struct fs_file_t f;
		char path[40];

		if (e.type != FS_DIR_ENTRY_FILE || len < 5 || strcasecmp(e.name + len - 5, ".MUFT") ||
		    snprintf(path, sizeof(path), "/SD:/%s", e.name) >= (int)sizeof(path)) {
			continue;
		}
		fs_file_t_init(&f);
		if (fs_open(&f, path, FS_O_RDWR)) {
			continue;
		}
		keep = rec_whole(read_at, &f, blocks, &heads);
		if (keep && keep + heads < blocks) {
			n += cut_at(&f, blocks - heads, keep, heads) ? 0 : 1;
		}
		fs_close(&f);
	}
	fs_closedir(&dir);
	return n;
}

int files_block(void *ctx, const uint8_t b[512])
{
	(void)ctx;
	return open_now && fs_write(&file, b, MUF_BLOCK) == MUF_BLOCK ? 0 : -1;
}

void files_close(void)
{
	if (open_now) {
		fs_close(&file);
		open_now = 0;
	}
}
