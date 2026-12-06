/* test_port.c - step 1: Port driver */
#include "lab_test.h"

#define LOCK  PortConf_PortPin_LockLed      /* output, push-pull, fixed */
#define AUX   PortConf_PortPin_AuxLed       /* output, open-drain, high, direction changeable */
#define SW    PortConf_PortPin_DoorSwitch   /* input, pull-up */
#define SENSE PortConf_PortPin_Sense        /* input, pull-down */
#define FLEX  PortConf_PortPin_Flex         /* output, DIO + one alternate mode, mode changeable */

static void setup(void) { Lab_Fresh(); }

/* the pad configuration register value of a pin, read directly (tests may look at registers) */
#if defined(VMCU_AURIX)
static uint32_t pad(Port_PinType pin)
{
    Vmcu_PortRegs *p = Vmcu_AurixPort(VMCU_PIN_PORT(pin));
    uint8_t i = VMCU_PIN_INDEX(pin);
    return (p->IOCR[PORT_IOCR_INDEX(i)] >> PORT_IOCR_PC_SHIFT(i)) & 0x1Fu;
}
#define PAD_OUT          0x10u   /* PCx: output, GPIO, push-pull */
#define PAD_OUT_OD       0x18u
#define PAD_IN_PULLUP    0x02u
#define PAD_IN_PULLDOWN  0x01u
#define PAD_IN_NOPULL    0x00u
#define PAD_ALT          0x15u   /* Flex in ALT5 */
#define FLEX_ALT         5u
static uint32_t latch(Port_PinType pin) { return (Vmcu_AurixPort(VMCU_PIN_PORT(pin))->OUT >> VMCU_PIN_INDEX(pin)) & 1u; }
static const volatile void *latch_reg(Port_PinType pin) { return &Vmcu_AurixPort(VMCU_PIN_PORT(pin))->OMR; }
static const volatile void *pad_reg(Port_PinType pin)
{
    return &Vmcu_AurixPort(VMCU_PIN_PORT(pin))->IOCR[PORT_IOCR_INDEX(VMCU_PIN_INDEX(pin))];
}
#else
static uint32_t pad(Port_PinType pin) { return SIUL2->MSCR[pin]; }
#define PAD_OUT          (SIUL2_MSCR_OBE | SIUL2_MSCR_IBE)
#define PAD_OUT_OD       (SIUL2_MSCR_OBE | SIUL2_MSCR_ODE | SIUL2_MSCR_IBE)
#define PAD_IN_PULLUP    (SIUL2_MSCR_IBE | SIUL2_MSCR_PUE | SIUL2_MSCR_PUS)
#define PAD_IN_PULLDOWN  (SIUL2_MSCR_IBE | SIUL2_MSCR_PUE)
#define PAD_IN_NOPULL    SIUL2_MSCR_IBE
#define PAD_ALT          (SIUL2_MSCR_OBE | SIUL2_MSCR_IBE | 1u)   /* Flex with SSS = 1 */
#define FLEX_ALT         1u
static uint32_t latch(Port_PinType pin) { return SIUL2->GPDO[pin] & 1u; }
static const volatile void *latch_reg(Port_PinType pin) { return &SIUL2->GPDO[pin]; }
static const volatile void *pad_reg(Port_PinType pin) { return &SIUL2->MSCR[pin]; }
#endif

static void init_configures_every_pad(void)
{
    Port_Init(&Port_Config);
    EXPECT_EQ(pad(LOCK), PAD_OUT);
    EXPECT_EQ(pad(AUX), PAD_OUT_OD);
    EXPECT_EQ(pad(SW), PAD_IN_PULLUP);
    EXPECT_EQ(pad(SENSE), PAD_IN_PULLDOWN);
    EXPECT_EQ(pad(FLEX), PAD_OUT);
    EXPECT_NO_DET();
}

static void init_sets_initial_levels(void)
{
    Port_Init(&Port_Config);
    EXPECT_EQ(latch(LOCK), 0u);
    EXPECT_EQ(latch(AUX), 1u);
    EXPECT_EQ(Vmcu_PinState(LOCK), 0);
    EXPECT_EQ(Vmcu_PinState(SW), 1);      /* pull-up, switch open */
    EXPECT_EQ(Vmcu_PinState(SENSE), 0);   /* pull-down, switch open */
    EXPECT_EQ(Vmcu_LedOn(AUX), 0);        /* open-drain released: the active-low LED is off */
}

static void level_is_written_before_the_pad_turns_output(void)
{
    Port_Init(&Port_Config);
    EXPECT_TRUE(RegLog_FirstWrite(latch_reg(AUX)) >= 0);
    EXPECT_TRUE(RegLog_FirstWrite(latch_reg(AUX)) < RegLog_FirstWrite(pad_reg(AUX)));
}

static void init_null_reports_init_failed(void)
{
    Port_Init(NULL_PTR);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_INIT, PORT_E_INIT_FAILED);
}

static void apis_before_init_report_uninit(void)
{
    Port_SetPinDirection(AUX, PORT_PIN_IN);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_DIRECTION, PORT_E_UNINIT);
    Port_SetPinMode(FLEX, PORT_PIN_MODE_DIO);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_MODE, PORT_E_UNINIT);
    Port_RefreshPortDirection();
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_REFRESH_PORT_DIRECTION, PORT_E_UNINIT);
    EXPECT_EQ(DetSpy_Count(), 3u);
}

static void set_direction_switches_a_changeable_pin(void)
{
    Port_Init(&Port_Config);
    Port_SetPinDirection(AUX, PORT_PIN_IN);
    EXPECT_EQ(pad(AUX), PAD_IN_NOPULL);
    Port_SetPinDirection(AUX, PORT_PIN_OUT);
    EXPECT_EQ(pad(AUX), PAD_OUT_OD);
    EXPECT_NO_DET();
}

static void set_direction_on_a_fixed_pin_is_refused(void)
{
    Port_Init(&Port_Config);
    Port_SetPinDirection(LOCK, PORT_PIN_IN);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_DIRECTION, PORT_E_DIRECTION_UNCHANGEABLE);
    EXPECT_EQ(pad(LOCK), PAD_OUT);
}

static void unknown_pin_reports_param_pin(void)
{
    Port_Init(&Port_Config);
    Port_SetPinDirection(9u, PORT_PIN_OUT);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_DIRECTION, PORT_E_PARAM_PIN);
    Port_SetPinMode(9u, PORT_PIN_MODE_DIO);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_MODE, PORT_E_PARAM_PIN);
}

static void set_mode_selects_the_alternate_function(void)
{
    Port_Init(&Port_Config);
    Port_SetPinMode(FLEX, PORT_PIN_MODE_ALT(FLEX_ALT));
    EXPECT_EQ(pad(FLEX), PAD_ALT);
    Port_SetPinMode(FLEX, PORT_PIN_MODE_DIO);
    EXPECT_EQ(pad(FLEX), PAD_OUT);
    EXPECT_NO_DET();
}

static void set_mode_not_in_the_allowed_list_is_refused(void)
{
    Port_Init(&Port_Config);
    Port_SetPinMode(FLEX, PORT_PIN_MODE_ALT(2u));
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_MODE, PORT_E_PARAM_INVALID_MODE);
    EXPECT_EQ(pad(FLEX), PAD_OUT);
}

static void set_mode_on_a_fixed_pin_is_refused(void)
{
    Port_Init(&Port_Config);
    Port_SetPinMode(LOCK, PORT_PIN_MODE_DIO);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_MODE, PORT_E_MODE_UNCHANGEABLE);
}

static void refresh_restores_only_fixed_pins(void)
{
    Port_Init(&Port_Config);
    Port_SetPinDirection(AUX, PORT_PIN_IN);   /* changeable: must stay an input */
#if defined(VMCU_AURIX)
    VMCU_MODIFY32(P00->IOCR[1], PORT_IOCR_PC_MASK(5u), 0u);   /* disturb LockLed: input, no pull */
#else
    VMCU_WRITE32(SIUL2->MSCR[LOCK], SIUL2_MSCR_IBE);
#endif
    Port_RefreshPortDirection();
    EXPECT_EQ(pad(LOCK), PAD_OUT);
    EXPECT_EQ(pad(AUX), PAD_IN_NOPULL);
    EXPECT_NO_DET();
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(1, init_configures_every_pad),
    TLIB_CASE(1, init_sets_initial_levels),
    TLIB_CASE(1, level_is_written_before_the_pad_turns_output),
    TLIB_CASE(1, init_null_reports_init_failed),
    TLIB_CASE(1, apis_before_init_report_uninit),
    TLIB_CASE(1, set_direction_switches_a_changeable_pin),
    TLIB_CASE(1, set_direction_on_a_fixed_pin_is_refused),
    TLIB_CASE(1, unknown_pin_reports_param_pin),
    TLIB_CASE(1, set_mode_selects_the_alternate_function),
    TLIB_CASE(1, set_mode_not_in_the_allowed_list_is_refused),
    TLIB_CASE(1, set_mode_on_a_fixed_pin_is_refused),
    TLIB_CASE(1, refresh_restores_only_fixed_pins),
};

const Tlib_Suite Suite_Port = { "Port", setup, s_cases, TLIB_COUNT(s_cases) };
