/* NIC-Tiros — SMP over the radio on a unit (smp_radio.h): a frame joined by the unit's logic goes
 * to MCUmgr as a request; MCUmgr's answer, made on its own work queue, waits here for the radio's
 * thread — one request at a time, Ham's way, so one answer is room enough. Built against nRF
 * Connect SDK v3.4.0, not run. */
#include <string.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/net_buf.h>
#include <zephyr/mgmt/mcumgr/smp/smp.h>
#include <zephyr/mgmt/mcumgr/transport/smp.h>
#include <mgmt/mcumgr/transport/smp_internal.h>   /* smp_rx_req, as the UDP transport takes it */
#include "smp_radio.h"
#include "smpfrag.h"

BUILD_ASSERT(CONFIG_MCUMGR_TRANSPORT_NETBUF_SIZE >= SMP_FRAME_MAX, "a whole frame in a buffer");

static struct smp_transport smpt;
static K_MUTEX_DEFINE(lock);
static uint8_t answer[SMP_FRAME_MAX];
static size_t answer_len;

static int output(struct net_buf *nb)
{
	k_mutex_lock(&lock, K_FOREVER);
	if (nb->len <= sizeof(answer)) {
		memcpy(answer, nb->data, nb->len);
		answer_len = nb->len;
	}
	k_mutex_unlock(&lock);
	smp_packet_free(nb);
	return 0;
}

static uint16_t get_mtu(const struct net_buf *nb)
{
	ARG_UNUSED(nb);
	return SMP_FRAME_MAX;
}

void smp_radio_request(const uint8_t *frame, size_t len)
{
	struct net_buf *nb = smp_packet_alloc();

	if (!nb) {
		return;
	}
	if (len > net_buf_tailroom(nb)) {
		smp_packet_free(nb);
		return;
	}
	net_buf_add_mem(nb, frame, len);
	smp_rx_req(&smpt, nb);
}

size_t smp_radio_answer(uint8_t *out, size_t cap)
{
	size_t n = 0;

	k_mutex_lock(&lock, K_FOREVER);
	if (answer_len && answer_len <= cap) {
		memcpy(out, answer, answer_len);
		n = answer_len;
	}
	answer_len = 0;
	k_mutex_unlock(&lock);
	return n;
}

static int smp_radio_init(void)
{
	smpt.functions.output = output;
	smpt.functions.get_mtu = get_mtu;
	return smp_transport_init(&smpt);
}

SYS_INIT(smp_radio_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
