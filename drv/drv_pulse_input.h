#ifndef __DRV_PULSE_INPUT_H__
#define __DRV_PULSE_INPUT_H__

/*_____ I N C L U D E S ____________________________________________________*/

/*_____ D E C L A R A T I O N S ____________________________________________*/

/*_____ D E F I N I T I O N S ______________________________________________*/

/*  
	template
	typedef struct _peripheral_manager_t
	{
		uint16_t* pu16Far;
		uint8_t u8Cmd;
		uint8_t au8Buf[33];
		uint8_t u8RecCnt;
		uint8_t bByPass;
	}PERIPHERAL_MANAGER_T;

	volatile PERIPHERAL_MANAGER_T g_PeripheralManager = 
	{
		.pu16Far = NULL,	//.pu16Far = 0	
		.u8Cmd = 0,
		.au8Buf = {0},		//.au8Buf = {100U, 200U},
		.u8RecCnt = 0,
		.bByPass = FALSE,
	};
	extern volatile PERIPHERAL_MANAGER_T g_PeripheralManager;
	
	/////////////////////////////////////////////////////////////
	
*/

/* 100us per tick (TAU0_0) */
#define PULSE_IN_TICK_US                           (100UL)

/* NEED map this to the actual INTP6 GPIO input level (0/1).
   Example: #define PULSE_IN_PORT_SAMPLE() (P1_bit.no7)  */
#ifndef PULSE_IN_PORT_SAMPLE
#define PULSE_IN_PORT_SAMPLE()                     (P2_bit.no3)
#endif

#define PULSE_IN_NO_EDGE_TIMEOUT_TICKS             (200UL) /* 20ms */

typedef struct
{
    /* raw widths (in 100us ticks) */
    volatile unsigned long high_cnt;
    volatile unsigned long low_cnt;
    volatile unsigned long total_cnt;

    /* derived results */
    volatile unsigned short duty_x10;         /* 0.1% unit, 0..1000 */
    volatile unsigned long  freq_hz;          /* valid only when period is known */

    /* watch-friendly */
    volatile unsigned long high_us;
    volatile unsigned long low_us;
    volatile unsigned long period_us;

    /* time base */
    volatile unsigned long tick_100us;

    /* edge / state */
    volatile unsigned long last_edge_tick;
    volatile unsigned char last_level;        /* current stable level after last edge */

    /* flags */
    volatile unsigned char high_done;
    volatile unsigned char low_done;
    volatile unsigned char calc_ready;

    /* fast force path */
    volatile unsigned char force_level;   /* 0 or 1 */
    volatile unsigned char force_valid;   /* 1 = forced 0/100% */
    volatile unsigned char ever_locked;
} pulse_input_state_t;

/*_____ M A C R O S ________________________________________________________*/

// #define ENABLE_LOG_PULSE_INPUT

/*_____ F U N C T I O N S __________________________________________________*/

extern volatile pulse_input_state_t g_pulse_in;

void drv_pulse_input_clear(void);
void drv_pulse_input_init(void);

/* call in timer ISR (100us tick) */
void drv_pulse_input_tick_isr(void);

/* call in interrupt ISR (both edge) */
void drv_pulse_input_irq_handler(void);

/* call in main loop */
void drv_pulse_input_poll(void);

/* print when calc_ready is set */
void drv_pulse_input_log(void);


#endif //__DRV_PULSE_INPUT_H__
