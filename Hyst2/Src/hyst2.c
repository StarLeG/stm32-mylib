#include "hyst2.h"

void hyst2Init(Hyst2 *h, bool risingActivates,
              float stage1On, float stage1Off,
              float stage2On, float stage2Off)
{
    h->risingActivates = risingActivates;
    h->stage1On = stage1On;
    h->stage1Off = stage1Off;
    h->stage2On = stage2On;
    h->stage2Off = stage2Off;

    hyst2Reset(h);
}

uint8_t hyst2Update(Hyst2 *h, float measurement)
{
    if (!h->risingActivates) {
        /* ступени включаются при падении измерения (например, нагрев) */
        if (h->stage < 2U && measurement <= h->stage2On) {
            h->stage = 2U;
        } else if (h->stage == 2U && measurement >= h->stage2Off) {
            h->stage = 1U; /* достаточно отогрелось - снимаем 2-ю ступень */
        }

        if (h->stage < 1U && measurement <= h->stage1On) {
            h->stage = 1U;
        } else if (h->stage == 1U && measurement >= h->stage1Off) {
            h->stage = 0U;
        }
    } else {
        /* ступени включаются при росте измерения (например, охлаждение) */
        if (h->stage < 2U && measurement >= h->stage2On) {
            h->stage = 2U;
        } else if (h->stage == 2U && measurement <= h->stage2Off) {
            h->stage = 1U;
        }

        if (h->stage < 1U && measurement >= h->stage1On) {
            h->stage = 1U;
        } else if (h->stage == 1U && measurement <= h->stage1Off) {
            h->stage = 0U;
        }
    }

    return h->stage;
}

void hyst2Reset(Hyst2 *h)
{
    h->stage = 0U;
}
