/* NIC-Tiros — Hamilton's Zephyr glue: what the parts of src/ share. */
#pragma once
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/spi.h>
#include "bus.h"
#include "settings.h"
#include "seal.h"
#include "sx1262.h"
#include "ubx.h"

/* a sensor's bus over Zephyr's SPI or I2C */
struct bus bus_spi(const struct spi_dt_spec *spec);
struct bus bus_i2c(const struct i2c_dt_spec *spec);

/* the radio */
const struct sx_io *radio_io(void);

/* AES-CCM by PSA, the 4 B tag: seal.h's ccm_fn */
int ccm_psa(const uint8_t key[16], const uint8_t nonce[NONCE_LEN], const uint8_t *aad, size_t aad_len,
	    const uint8_t *in, uint8_t *out, size_t len, uint8_t tag[4], int encrypt);

/* the GNSS: its UART parsed, its pulse captured on the unit's clock (k_cycle_get_64's) */
typedef void (*gnss_pvt_fn)(const struct nav_pvt *v, uint64_t pps_cycles, int pps_fresh);
/* Started once the receiver speaks, set up, its first UBX frame waited for: 0, −ETIMEDOUT when
 * it does not speak or does not answer. */
int gnss_start(gnss_pvt_fn on_pvt, uint16_t rate_ms);
void gnss_stop(void);                    /* before its rail goes off: our pins let go of it */

/* the boot log (boot.c): this start's record, written as the start goes */
void boot_begin(void);                                  /* the reset's cause, the watchdog started */
uint16_t boot_reset(void);                              /* RESETREAS as this start found it */
void boot_feed(void);                                   /* the watchdog fed */
void boot_step(unsigned step, unsigned result, int err, uint32_t ms);   /* a step done, the record kept */
void boot_power(uint8_t pmic, uint16_t cell_mv);
void boot_number(uint32_t number);                      /* the store up: the run before closed */
void boot_whole(uint32_t ms);                           /* the start came to its end */
void boot_image_keep(void);                             /* a new image confirmed, its run whole */
void boot_utc(uint32_t utc);                            /* the start's UTC, once known */
void boot_phase(int phase);                             /* kept through a watchdog's reset */
void boot_end(uint8_t end);                             /* an orderly end, by the run itself */
unsigned boot_records(uint8_t *out, unsigned n);        /* up to n records, the newest first */

/* what is kept through a restart */
struct keep { uint16_t set; uint8_t key[16], number; uint32_t count, session; };
int store_load(struct keep *k);
int store_set(const struct keep *k);
void store_count(struct keep *k, uint32_t count);     /* kept 64 ahead, as Ham does */
void store_boot(const uint8_t rec[64]);                /* the boot log's ring: its slot by its number */
unsigned store_boot_read(uint8_t *out, unsigned n);    /* up to n records, the newest first: how many */
int store_table_get(struct settings *s);                /* the kept table onto *s: 0, -1 none */
int store_table(const struct settings *s);              /* the table kept: 0 */
uint32_t store_params_crc(void);                        /* PARAMS.TXT's CRC as last written */
void store_params(uint32_t crc);
size_t store_gauge_get(const uint8_t **state);          /* the fuel gauge's state kept: its length */
void store_gauge(const uint8_t *state, size_t n);
void store_factory(struct keep *k);                     /* the factory settings: what is forgotten */

/* the disk: FAT on the SD NAND or the card */
int files_card(void);                                   /* the card started: 0 */
int files_card_off(void);                               /* … and let go whole, before its supply goes */
int files_mount(void);                                  /* mounted, the free space known: 0 */
int files_unmount(void);                                /* the disk let go, to the computer */
int files_tiros_rst(void);                              /* TIROS.RST there and deleted: 1 */
int files_tiros_set(struct keep *k);                    /* TIROS.SET taken and deleted: 1 taken */
int files_params(struct settings *s);                   /* PARAMS.TXT read, written back: 1 taken */
int files_sweep(void);                                  /* records never ended cut: how many */
int files_boot_log(const uint8_t *recs, unsigned n);    /* BOOT.LOG written anew: its lines, -1 */
uint32_t files_room(void);                              /* a file's room, blocks */
int files_open(const char *name, uint32_t room);
int files_block(void *ctx, const uint8_t b[512]);       /* the MUF writer's write */
int files_place(void *ctx, uint32_t index, const uint8_t b[512]);   /* a block at its place */
int files_cut(uint32_t from, uint32_t to, uint32_t heads);          /* the mirror moved, cut */
void files_close(void);
