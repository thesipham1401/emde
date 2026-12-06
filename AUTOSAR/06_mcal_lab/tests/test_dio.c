/* test_dio.c - step 2: DIO driver (Port_Init with the fixture configuration runs first) */
#include "lab_test.h"

#define LOCK  DioConf_DioChannel_LockLed
#define AUX   DioConf_DioChannel_AuxLed
#define SW    DioConf_DioChannel_DoorSwitch
#define SENSE DioConf_DioChannel_Sense
#define BUS   DioConf_DioPort_BusPort

static void setup(void)
{
    Lab_Fresh();
    Port_Init(&Port_Config);
}

static void write_channel_drives_the_pad(void)
{
    Dio_WriteChannel(LOCK, STD_HIGH);
    EXPECT_EQ(Vmcu_PinState(LOCK), 1);
    EXPECT_EQ(Vmcu_LedOn(LOCK), 1);
    Dio_WriteChannel(LOCK, STD_LOW);
    EXPECT_EQ(Vmcu_PinState(LOCK), 0);
    EXPECT_NO_DET();
}

static void write_is_one_atomic_register_write(void)
{
    Dio_WriteChannel(LOCK, STD_HIGH);
    (void)Dio_FlipChannel(LOCK);
#if defined(VMCU_AURIX)
    EXPECT_EQ(RegLog_WritesTo(&P00->OUT), 0u);   /* no read-modify-write of Pn_OUT */
    EXPECT_EQ(RegLog_WritesTo(&P00->OMR), 2u);
#else
    EXPECT_EQ(RegLog_WritesTo(&SIUL2->GPDO[LOCK]), 2u);
#endif
}

static void read_channel_returns_the_pad_level(void)
{
    EXPECT_EQ(Dio_ReadChannel(SW), STD_HIGH);
    Vmcu_SetSwitch(SW, 1);
    EXPECT_EQ(Dio_ReadChannel(SW), STD_LOW);
    EXPECT_EQ(Dio_ReadChannel(SENSE), STD_LOW);
    Vmcu_SetSwitch(SENSE, 1);
    EXPECT_EQ(Dio_ReadChannel(SENSE), STD_HIGH);
    Dio_WriteChannel(LOCK, STD_HIGH);
    EXPECT_EQ(Dio_ReadChannel(LOCK), STD_HIGH);   /* an output reads back its pad */
    EXPECT_NO_DET();
}

static void write_to_an_input_changes_only_the_latch(void)
{
    Dio_WriteChannel(SENSE, STD_HIGH);
    EXPECT_EQ(Dio_ReadChannel(SENSE), STD_LOW);
#if defined(VMCU_AURIX)
    EXPECT_EQ((P00->OUT >> 8) & 1u, 1u);
#else
    EXPECT_EQ(SIUL2->GPDO[SENSE], 1u);
#endif
}

static void flip_toggles_and_returns_the_new_level(void)
{
    EXPECT_EQ(Dio_FlipChannel(LOCK), STD_HIGH);
    EXPECT_EQ(Vmcu_PinState(LOCK), 1);
    EXPECT_EQ(Dio_FlipChannel(LOCK), STD_LOW);
    EXPECT_EQ(Vmcu_PinState(LOCK), 0);
}

static void open_drain_pulls_low_or_releases(void)
{
    Dio_WriteChannel(AUX, STD_LOW);
    EXPECT_EQ(Vmcu_PinState(AUX), 0);
    EXPECT_EQ(Vmcu_LedOn(AUX), 1);   /* active-low LED */
    Dio_WriteChannel(AUX, STD_HIGH);
    EXPECT_EQ(Vmcu_PinState(AUX), -1);
    EXPECT_EQ(Vmcu_LedOn(AUX), 0);
}

static void write_and_read_a_whole_port(void)
{
    Dio_WritePort(BUS, 0x000Au);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus0), 0);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus1), 1);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus2), 0);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus3), 1);
    EXPECT_EQ(Dio_ReadPort(BUS) & 0x000Fu, 0x000Au);   /* the other 12 pins are unused and float */
    EXPECT_NO_DET();
}

static void channel_groups_use_mask_and_offset(void)
{
    Dio_WriteChannel(DioConf_DioChannel_Bus0, STD_HIGH);
    Dio_WriteChannelGroup(DioConf_DioChannelGroup_Upper2, 0x3u);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus0), 1);   /* outside the group: unchanged */
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus1), 0);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus2), 1);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus3), 1);
    EXPECT_EQ(Dio_ReadChannelGroup(DioConf_DioChannelGroup_Upper2), 0x3u);
    EXPECT_EQ(Dio_ReadChannelGroup(DioConf_DioChannelGroup_Nibble), 0xDu);
    Dio_WriteChannelGroup(DioConf_DioChannelGroup_Upper2, 0x1u);
    EXPECT_EQ(Dio_ReadChannelGroup(DioConf_DioChannelGroup_Nibble), 0x5u);
    EXPECT_NO_DET();
}

static void invalid_ids_report_det(void)
{
    static const Dio_ChannelGroupType notConfigured = { 0x3u, 0u, 2u };
    EXPECT_EQ(Dio_ReadChannel(9u), STD_LOW);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_READ_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID);
    Dio_WriteChannel(9u, STD_HIGH);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_WRITE_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID);
    (void)Dio_FlipChannel(9u);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_FLIP_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID);
    EXPECT_EQ(Dio_ReadPort(5u), 0u);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_READ_PORT, DIO_E_PARAM_INVALID_PORT_ID);
    Dio_WritePort(5u, 0xFFFFu);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_WRITE_PORT, DIO_E_PARAM_INVALID_PORT_ID);
    EXPECT_EQ(Dio_ReadChannelGroup(NULL_PTR), 0u);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_READ_CHANNEL_GROUP, DIO_E_PARAM_INVALID_GROUP);
    Dio_WriteChannelGroup(&notConfigured, 0x3u);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_WRITE_CHANNEL_GROUP, DIO_E_PARAM_INVALID_GROUP);
    EXPECT_EQ(DetSpy_Count(), 7u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(2, write_channel_drives_the_pad),
    TLIB_CASE(2, write_is_one_atomic_register_write),
    TLIB_CASE(2, read_channel_returns_the_pad_level),
    TLIB_CASE(2, write_to_an_input_changes_only_the_latch),
    TLIB_CASE(2, flip_toggles_and_returns_the_new_level),
    TLIB_CASE(2, open_drain_pulls_low_or_releases),
    TLIB_CASE(2, write_and_read_a_whole_port),
    TLIB_CASE(2, channel_groups_use_mask_and_offset),
    TLIB_CASE(2, invalid_ids_report_det),
};

const Tlib_Suite Suite_Dio = { "Dio", setup, s_cases, TLIB_COUNT(s_cases) };
