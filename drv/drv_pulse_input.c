/*_____ I N C L U D E S ____________________________________________________*/
// #include <stdio.h>
#include "r_smc_entry.h"

#include "drv_pulse_input.h"

/*_____ D E C L A R A T I O N S ____________________________________________*/

/*_____ D E F I N I T I O N S ______________________________________________*/

/* global state */
volatile pulse_input_state_t g_pulse_in;

/* edge latch from ISR */
static volatile unsigned char s_edge_pending = 0U;
static volatile unsigned long s_edge_tick = 0UL;
static volatile unsigned char s_edge_level = 0U;

/*_____ M A C R O S ________________________________________________________*/

/*_____ F U N C T I O N S __________________________________________________*/

/* local helpers */
static unsigned long ticks_to_us(unsigned long t)
{
    return (t * (unsigned long)PULSE_IN_TICK_US);
}

static unsigned short calc_duty_x10(unsigned long high, unsigned long total)
{
    unsigned long tmp;

    if (total == 0UL)
    {
        return 0U;
    }

    tmp = (high * 1000UL + (total / 2UL)) / total;
    if (tmp > 1000UL)
    {
        tmp = 1000UL;
    }
    return (unsigned short)tmp;
}

static unsigned long calc_freq_hz(unsigned long total_ticks)
{
    unsigned long period_us;

    if (total_ticks == 0UL)
    {
        return 0UL;
    }

    period_us = ticks_to_us(total_ticks);
    if (period_us == 0UL)
    {
        return 0UL;
    }

    return (1000000UL + (period_us / 2UL)) / period_us;
}

/* public APIs */
void drv_pulse_input_clear(void)
{
    g_pulse_in.high_cnt = 0UL;
    g_pulse_in.low_cnt = 0UL;
    g_pulse_in.total_cnt = 0UL;

    g_pulse_in.duty_x10 = 0U;
    g_pulse_in.freq_hz = 0UL;

    g_pulse_in.high_us = 0UL;
    g_pulse_in.low_us = 0UL;
    g_pulse_in.period_us = 0UL;

    g_pulse_in.tick_100us = 0UL;
    g_pulse_in.last_edge_tick = 0UL;
    g_pulse_in.last_level = 0U;

    g_pulse_in.high_done = 0U;
    g_pulse_in.low_done = 0U;
    g_pulse_in.calc_ready = 0U;

    g_pulse_in.force_valid = 0U;
    g_pulse_in.force_level = 0U;
    g_pulse_in.ever_locked = 0U;

    s_edge_pending = 0U;
}

void drv_pulse_input_init(void)
{
    unsigned char lvl;

    drv_pulse_input_clear();

    lvl = (unsigned char)(PULSE_IN_PORT_SAMPLE() & 0x01U);
    g_pulse_in.last_level = lvl;
    g_pulse_in.force_level = lvl;

    g_pulse_in.last_edge_tick = g_pulse_in.tick_100us;
}

/* TAU0_0 100us tick */
void drv_pulse_input_tick_isr(void)
{
    g_pulse_in.tick_100us++;
}

/* INTP6 both-edge ISR */
void drv_pulse_input_irq_handler(void)
{
    unsigned char p0;
    unsigned char p1;

    p0 = (unsigned char)(PULSE_IN_PORT_SAMPLE() & 0x01U);
    p1 = (unsigned char)(PULSE_IN_PORT_SAMPLE() & 0x01U);

    if (p0 == p1)
    {
        s_edge_tick = g_pulse_in.tick_100us;
        s_edge_level = p0;
        s_edge_pending = 1U;
    }
}

/* main loop */
void drv_pulse_input_poll(void)
{
    unsigned long dt;
    unsigned long now;

    /* cancel force mode as soon as level changes */
    if (g_pulse_in.force_valid != 0U)
    {
        if ((PULSE_IN_PORT_SAMPLE() & 0x01U) != g_pulse_in.force_level)
        {
            g_pulse_in.force_valid = 0U;
        }
    }

    if (s_edge_pending != 0U)
    {
        s_edge_pending = 0U;


        dt = s_edge_tick - g_pulse_in.last_edge_tick;

        if (s_edge_level != 0U)
        {
            /* rising edge: previous LOW width */
            g_pulse_in.low_cnt = dt;
            g_pulse_in.low_done = 1U;
        }
        else
        {
            /* falling edge: previous HIGH width */
            g_pulse_in.high_cnt = dt;
            g_pulse_in.high_done = 1U;
        }

        g_pulse_in.last_edge_tick = s_edge_tick;
        g_pulse_in.last_level = s_edge_level;
    }

    /* only calculate when a full period is captured */
    if ((g_pulse_in.high_done != 0U) &&
        (g_pulse_in.low_done != 0U))
    {
        g_pulse_in.total_cnt = g_pulse_in.high_cnt + g_pulse_in.low_cnt;

        g_pulse_in.high_us = ticks_to_us(g_pulse_in.high_cnt);
        g_pulse_in.low_us  = ticks_to_us(g_pulse_in.low_cnt);
        g_pulse_in.period_us = ticks_to_us(g_pulse_in.total_cnt);

        g_pulse_in.duty_x10 = calc_duty_x10(
                                g_pulse_in.high_cnt,
                                g_pulse_in.total_cnt);

        g_pulse_in.freq_hz = calc_freq_hz(g_pulse_in.total_cnt);

        g_pulse_in.calc_ready = 1U;        
        g_pulse_in.ever_locked = 1U;

        /* prepare next cycle */
        g_pulse_in.high_done = 0U;
        g_pulse_in.low_done = 0U;
    }

    /* ---------- fast 0% / 100% path (no edge only) ---------- */
    if ((g_pulse_in.ever_locked == 0U) &&
        (g_pulse_in.force_valid == 0U))
    {
        now = g_pulse_in.tick_100us;

        if ((now - g_pulse_in.last_edge_tick) >=
            PULSE_IN_NO_EDGE_TIMEOUT_TICKS)
        {
            g_pulse_in.force_level =
                (unsigned char)(PULSE_IN_PORT_SAMPLE() & 0x01U);

            g_pulse_in.duty_x10 =
                (g_pulse_in.force_level != 0U) ? 1000U : 0U;

            g_pulse_in.freq_hz = 0UL;

            g_pulse_in.high_done = 0U;
            g_pulse_in.low_done  = 0U;
            
            g_pulse_in.force_valid = 1U;
            g_pulse_in.calc_ready = 1U;

            g_pulse_in.last_edge_tick = now;
        }
    }    

}

void drv_pulse_input_log(void)
{
    if (g_pulse_in.calc_ready == 0U)
    {
        return;
    }

    g_pulse_in.calc_ready = 0U;

#if defined(ENABLE_LOG_PULSE_INPUT)
    printf_tiny(
        "IN Freq:%luHz H:%luus L:%luus Duty:%u.%u%%\r\n",
        g_pulse_in.freq_hz,
        g_pulse_in.high_us,
        g_pulse_in.low_us,
        (unsigned int)(g_pulse_in.duty_x10 / 10U),
        (unsigned int)(g_pulse_in.duty_x10 % 10U));
#endif
}

