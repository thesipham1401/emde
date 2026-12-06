/* Port.h - AUTOSAR R4.4 Port driver (lab subset). Module ID 124. */
#ifndef PORT_H
#define PORT_H

#include "Std_Types.h"

#define PORT_MODULE_ID 124u
#define PORT_INSTANCE_ID 0u

/* service IDs (SWS Port, R4.4) */
#define PORT_SID_INIT                   0x00u
#define PORT_SID_SET_PIN_DIRECTION      0x01u
#define PORT_SID_REFRESH_PORT_DIRECTION 0x02u
#define PORT_SID_SET_PIN_MODE           0x04u

/* development errors */
#define PORT_E_PARAM_PIN              0x0Au
#define PORT_E_DIRECTION_UNCHANGEABLE 0x0Bu
#define PORT_E_INIT_FAILED            0x0Cu
#define PORT_E_PARAM_INVALID_MODE     0x0Du
#define PORT_E_MODE_UNCHANGEABLE      0x0Eu
#define PORT_E_UNINIT                 0x0Fu
#define PORT_E_PARAM_POINTER          0x10u

typedef uint16 Port_PinType;       /* lab: hardware pin ID, port * 16 + pin */
typedef uint8  Port_PinModeType;   /* PORT_PIN_MODE_DIO or PORT_PIN_MODE_ALTn */

typedef enum {
    PORT_PIN_IN = 0,
    PORT_PIN_OUT = 1
} Port_PinDirectionType;

/* lab mode values: DIO = GPIO, ALTn = alternate function n (AURIX: ALT1..7, SPC58: SSS 1..15) */
#define PORT_PIN_MODE_DIO  ((Port_PinModeType)0u)
#define PORT_PIN_MODE_ALT(n) ((Port_PinModeType)(n))

/* lab extensions: pull and output driver */
#define PORT_PULL_NONE 0u
#define PORT_PULL_UP   1u
#define PORT_PULL_DOWN 2u

typedef struct {
    Port_PinType          Pin;                  /* hardware pin ID */
    Port_PinDirectionType Direction;            /* direction after Port_Init */
    Port_PinModeType      Mode;                 /* mode after Port_Init */
    uint8                 Level;                /* output level after Port_Init (STD_LOW/STD_HIGH) */
    uint8                 Pull;                 /* PORT_PULL_* */
    boolean               OpenDrain;
    boolean               DirectionChangeable;
    boolean               ModeChangeable;
    uint16                AllowedModes;         /* bit n set: mode n is allowed */
    uint32                InitReg;              /* AURIX: 5-bit PCx code; SPC58: complete MSCR value */
} Port_PinConfigType;

typedef struct {
    const Port_PinConfigType *Pins;
    uint16                    PinCount;
} Port_ConfigType;

#include "Port_Cfg.h"   /* generated: PortConf_PortPin_<Name> symbols */

void Port_Init(const Port_ConfigType *ConfigPtr);
void Port_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction);
void Port_RefreshPortDirection(void);
void Port_SetPinMode(Port_PinType Pin, Port_PinModeType Mode);

/* lab: forget the initialised state (tests call it between test cases) */
void Port_Lab_Reset(void);

#endif /* PORT_H */
