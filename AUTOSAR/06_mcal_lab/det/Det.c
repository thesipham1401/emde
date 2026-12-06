/* Det.c - Default Error Tracer (lab version) */
#include "Det.h"
#include "vmcu.h"
#include <stdio.h>

typedef struct { uint16 module; uint8 id; const char *name; } NameEntry;

/* module, service and error names from the R4.4 SWS documents (Mcu 101, Gpt 100, Dio 120, Port 124) */
static const NameEntry s_apis[] = {
    { 101u, 0x00u, "Mcu_Init" }, { 101u, 0x02u, "Mcu_InitClock" }, { 101u, 0x03u, "Mcu_DistributePllClock" },
    { 101u, 0x04u, "Mcu_GetPllStatus" },
    { 124u, 0x00u, "Port_Init" }, { 124u, 0x01u, "Port_SetPinDirection" }, { 124u, 0x02u, "Port_RefreshPortDirection" },
    { 124u, 0x04u, "Port_SetPinMode" },
    { 120u, 0x00u, "Dio_ReadChannel" }, { 120u, 0x01u, "Dio_WriteChannel" }, { 120u, 0x02u, "Dio_ReadPort" },
    { 120u, 0x03u, "Dio_WritePort" }, { 120u, 0x04u, "Dio_ReadChannelGroup" }, { 120u, 0x05u, "Dio_WriteChannelGroup" },
    { 120u, 0x11u, "Dio_FlipChannel" },
    { 100u, 0x01u, "Gpt_Init" }, { 100u, 0x03u, "Gpt_GetTimeElapsed" }, { 100u, 0x04u, "Gpt_GetTimeRemaining" },
    { 100u, 0x05u, "Gpt_StartTimer" }, { 100u, 0x06u, "Gpt_StopTimer" }, { 100u, 0x07u, "Gpt_EnableNotification" },
    { 100u, 0x08u, "Gpt_DisableNotification" },
};

static const NameEntry s_errors[] = {
    { 101u, 0x0Au, "MCU_E_PARAM_CONFIG" }, { 101u, 0x0Bu, "MCU_E_PARAM_CLOCK" }, { 101u, 0x0Eu, "MCU_E_PLL_NOT_LOCKED" },
    { 101u, 0x0Fu, "MCU_E_UNINIT" }, { 101u, 0x10u, "MCU_E_PARAM_POINTER" },
    { 124u, 0x0Au, "PORT_E_PARAM_PIN" }, { 124u, 0x0Bu, "PORT_E_DIRECTION_UNCHANGEABLE" }, { 124u, 0x0Cu, "PORT_E_INIT_FAILED" },
    { 124u, 0x0Du, "PORT_E_PARAM_INVALID_MODE" }, { 124u, 0x0Eu, "PORT_E_MODE_UNCHANGEABLE" }, { 124u, 0x0Fu, "PORT_E_UNINIT" },
    { 124u, 0x10u, "PORT_E_PARAM_POINTER" },
    { 120u, 0x0Au, "DIO_E_PARAM_INVALID_CHANNEL_ID" }, { 120u, 0x14u, "DIO_E_PARAM_INVALID_PORT_ID" },
    { 120u, 0x1Fu, "DIO_E_PARAM_INVALID_GROUP" }, { 120u, 0x20u, "DIO_E_PARAM_POINTER" },
    { 100u, 0x0Au, "GPT_E_UNINIT" }, { 100u, 0x0Bu, "GPT_E_BUSY" }, { 100u, 0x0Du, "GPT_E_ALREADY_INITIALIZED" },
    { 100u, 0x0Eu, "GPT_E_INIT_FAILED" }, { 100u, 0x14u, "GPT_E_PARAM_CHANNEL" }, { 100u, 0x15u, "GPT_E_PARAM_VALUE" },
    { 100u, 0x16u, "GPT_E_PARAM_POINTER" },
};

static DetSpy_EntryType s_last;
static uint32 s_count;

static const char *lookup(const NameEntry *t, size_t n, uint16 module, uint8 id, char *fallback)
{
    size_t i;
    for (i = 0u; i < n; i++) if (t[i].module == module && t[i].id == id) return t[i].name;
    sprintf(fallback, "0x%02X", (unsigned)id);
    return fallback;
}

static const char *module_name(uint16 module)
{
    switch (module) {
    case 100u: return "Gpt";
    case 101u: return "Mcu";
    case 120u: return "Dio";
    case 124u: return "Port";
    default:   return "?";
    }
}

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    char a[8], e[8];
    s_last.ModuleId = ModuleId;
    s_last.InstanceId = InstanceId;
    s_last.ApiId = ApiId;
    s_last.ErrorId = ErrorId;
    s_count++;
    Vmcu_Emitf("{\"type\":\"det\",\"t\":%llu,\"module\":\"%s\",\"moduleId\":%u,\"instance\":%u,\"api\":\"%s\",\"error\":\"%s\"}",
               (unsigned long long)Vmcu_Now(), module_name(ModuleId), (unsigned)ModuleId, (unsigned)InstanceId,
               lookup(s_apis, sizeof s_apis / sizeof s_apis[0], ModuleId, ApiId, a),
               lookup(s_errors, sizeof s_errors / sizeof s_errors[0], ModuleId, ErrorId, e));
    return E_OK;
}

void DetSpy_Reset(void)
{
    s_count = 0u;
    s_last.ModuleId = 0u;
    s_last.InstanceId = 0u;
    s_last.ApiId = 0u;
    s_last.ErrorId = 0u;
}

uint32 DetSpy_Count(void) { return s_count; }
DetSpy_EntryType DetSpy_Last(void) { return s_last; }
