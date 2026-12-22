/* BswM.h - the lab's basic software mode manager, reduced (integration lab, I6). Provided, like os/ and ecum/.
 *
 * BswM arbitrates mode requests against rules and runs action lists:
 *
 *   mode request port   one source of a mode: EcuM's state (BswMEcuMIndication), an application requester
 *                       (BswMGenericRequest, BswM_RequestMode(RequesterId, Mode)) or a BswM timer (BswMTimer: STOPPED, STARTED,
 *                       EXPIRED). BswMRequestProcessing IMMEDIATE arbitrates in the caller's context at once; DEFERRED waits
 *                       for the next BswM_MainFunction (timers are always deferred: they count in BswM_MainFunction)
 *   mode condition      a port EQUALS (or EQUALS_NOT) a mode
 *   logical expression  AND, OR, NAND or XOR of conditions and expressions
 *   rule                an expression; TRUE runs its true action list, FALSE its false one. An action list with execution
 *                       TRIGGER runs only when the rule's result changes (from BswMRuleInitState at first); CONDITION every
 *                       time the rule is arbitrated with that result. A rule is arbitrated whenever a port it uses gets a
 *                       request, even one that repeats the mode
 *   action list         actions in order (BswMActionListItemIndex); BswMAbortOnFail stops the list at a failed action
 *   action              BswMUserCallout (the lab's catalog: Comms_Start, Comms_Stop), BswMTimerControl (START with a value,
 *                       STOP) or BswMEcuMGoDownHaltPoll (EcuM shuts the ECU down: ShutdownOS, then the TCAN2451 cuts VCC1)
 *
 * The configuration is the BswM module of config/aurix/Mcal.arxml (the generator writes os/BswM_Cfg.c). EcuM_StartupTwo calls
 * BswM_Init and then indicates ECUM_STATE_RUN. Without a BswM module nothing is arbitrated (the requests are dropped).
 * Events: bswmMeta at BswM_Init; bswm {ev: mode, rule, list, action, main} as they happen (tools/timing.py, step 24). */
#ifndef BSWM_H
#define BSWM_H

#include "Std_Types.h"

typedef uint16 BswM_UserType;
typedef uint16 BswM_ModeType;
#define BSWM_MODE_UNDEFINED 0xFFFFu   /* a port without BswMModeInitValue before its first request: a rule that uses it is not arbitrated */

/* EcuM's states as BswMEcuMIndication sees them */
#define ECUM_STATE_STARTUP  0u
#define ECUM_STATE_RUN      1u
#define ECUM_STATE_POST_RUN 2u
#define ECUM_STATE_SHUTDOWN 3u
/* a BswM timer's modes */
#define BSWM_TIMER_STOPPED 0u
#define BSWM_TIMER_STARTED 1u
#define BSWM_TIMER_EXPIRED 2u

#define BSWM_SRC_ECUM_INDICATION 0u
#define BSWM_SRC_GENERIC_REQUEST 1u
#define BSWM_SRC_TIMER           2u
#define BSWM_IMMEDIATE 0u
#define BSWM_DEFERRED  1u

typedef struct {
    const char   *Name;
    uint8         Source;        /* BSWM_SRC_* */
    BswM_UserType RequesterId;   /* GENERIC_REQUEST: BswMModeRequesterId */
    BswM_ModeType MaxMode;       /* GENERIC_REQUEST: BswMRequestedModeMax */
    uint8         Timer;         /* TIMER: the BswMTimer */
    uint8         Processing;    /* BSWM_IMMEDIATE or BSWM_DEFERRED */
    BswM_ModeType InitMode;      /* the mode before the first request (BswMModeInitValue; BSWM_MODE_UNDEFINED without; a timer STOPPED) */
} BswM_PortType;

typedef struct {
    const char   *Name;
    uint8         Port;
    boolean       Equals;        /* BSWM_EQUALS (TRUE) or BSWM_EQUALS_NOT */
    BswM_ModeType Value;
} BswM_ConditionType;

#define BSWM_ARG_CONDITION  0u
#define BSWM_ARG_EXPRESSION 1u
typedef struct { uint8 Kind; uint8 Index; } BswM_ArgType;

#define BSWM_AND  0u
#define BSWM_OR   1u
#define BSWM_NAND 2u
#define BSWM_XOR  3u
typedef struct {
    const char         *Name;
    uint8               Operator;
    const BswM_ArgType *Args;
    uint8               ArgCount;
} BswM_ExpressionType;

#define BSWM_FALSE     0u
#define BSWM_TRUE      1u
#define BSWM_UNDEFINED 2u
#define BSWM_NO_LIST   0xFFu
typedef struct {
    const char  *Name;
    BswM_ArgType Expression;     /* BswMRuleExpressionRef: a condition or an expression */
    uint8        InitState;      /* BswMRuleInitState */
    uint8        TrueList;       /* BswMRuleTrueActionList, or BSWM_NO_LIST */
    uint8        FalseList;      /* BswMRuleFalseActionList, or BSWM_NO_LIST */
} BswM_RuleType;

#define BSWM_ITEM_ACTION 0u
#define BSWM_ITEM_LIST   1u
typedef struct { uint8 Kind; uint8 Index; boolean AbortOnFail; } BswM_ItemType;

typedef struct {
    const char          *Name;
    boolean              Trigger;   /* BswMActionListExecution BSWM_TRIGGER (TRUE) or BSWM_CONDITION */
    const BswM_ItemType *Items;
    uint8                ItemCount;
} BswM_ActionListType;

#define BSWM_ACTION_USER_CALLOUT  0u
#define BSWM_ACTION_TIMER_START   1u
#define BSWM_ACTION_TIMER_STOP    2u
#define BSWM_ACTION_ECUM_GODOWN   3u
typedef struct {
    const char     *Name;
    uint8           Kind;
    Std_ReturnType (*Callout)(void);   /* USER_CALLOUT */
    const char     *CalloutName;
    uint8           Timer;             /* TIMER_START, TIMER_STOP */
    uint32          TimerMs;           /* TIMER_START: BswMTimerValue */
} BswM_ActionType;

typedef struct { const char *Name; } BswM_TimerType;

typedef struct {
    boolean                    Configured;     /* FALSE: no BswM module */
    uint32                     MainPeriodMs;   /* BswMGeneral/BswMMainFunctionPeriod: what one BswM_MainFunction call counts */
    const BswM_PortType       *Ports;        uint8 PortCount;
    const BswM_ConditionType  *Conditions;   uint8 ConditionCount;
    const BswM_ExpressionType *Expressions;  uint8 ExpressionCount;
    const BswM_RuleType       *Rules;        uint8 RuleCount;
    const BswM_ActionListType *Lists;        uint8 ListCount;
    const BswM_ActionType     *Actions;      uint8 ActionCount;
    const BswM_TimerType      *Timers;       uint8 TimerCount;
} BswM_ConfigType;

extern const BswM_ConfigType BswM_Config;   /* os/BswM_Cfg.c (generated) */

void BswM_Init(const BswM_ConfigType *ConfigPtr);
void BswM_Deinit(void);
void BswM_RequestMode(BswM_UserType RequesterId, BswM_ModeType RequestedMode);
void BswM_EcuM_CurrentState(uint8 CurrentState);
void BswM_MainFunction(void);

/* the lab's user callouts (BswMUserCalloutFunction): the generator knows these names */
Std_ReturnType BswM_Lab_Comms_Start(void);   /* Comms_Start: the Comms items start again */
Std_ReturnType BswM_Lab_Comms_Stop(void);    /* Comms_Stop: no new Comms item starts; the requester reports STOPPED once idle */

#endif /* BSWM_H */
