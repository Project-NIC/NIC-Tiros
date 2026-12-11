/* NIC-Tiros — the magnet read while the unit runs (hamilton/README.md, *The power, the magnet and the
 * light*): a hold acts when it is let go, by how long it was held — under 6 s the cell's state
 * shown, 6 s and more off. The magnet is the PMIC's SHPHLD, read through its events on its
 * interrupt; its Hall switch also takes the PMIC out of ship mode, and held 10 s restarts the
 * board by the PMIC alone. A magnet there already at the start is the switching-on hold, no
 * gesture. Not run on hardware. */
#ifndef TIROS_MAGNET_H
#define TIROS_MAGNET_H

#include <stdbool.h>

enum magnet_event {
	MAGNET_SHORT,            /* let go under 6 s */
	MAGNET_OFF,              /* held 6 s and let go */
};

#define MAGNET_OFF_MS 6000

int magnet_init(void (*cb)(enum magnet_event));   /* cb from the system's work queue */
bool magnet_held(void);
void magnet_forget(void);        /* the hold there now tells nothing when it is let go */

#endif
