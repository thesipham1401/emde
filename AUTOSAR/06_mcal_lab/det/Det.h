/* Det.h - Default Error Tracer (lab version): reports go to the dashboard and to a test spy */
#ifndef DET_H
#define DET_H

#include "Std_Types.h"

#define DET_MODULE_ID 15u

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId);
/* runtime errors (AUTOSAR R4.4 Det_ReportRuntimeError): a fault that is not a misuse of the API, e.g. a hardware that never answers.
 * Recorded by the test spy; the event stream and the dashboard mark it "kind":"runtime" (development errors: "development").
 * Lab stand-in: the SPI hang report SPI_E_HARDWARE_ERROR is a Dem production error in AUTOSAR; the lab has no Dem. */
Std_ReturnType Det_ReportRuntimeError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId);

/* ---- test spy ---- */
typedef struct {
    uint16 ModuleId;
    uint8  InstanceId;
    uint8  ApiId;
    uint8  ErrorId;
} DetSpy_EntryType;

void             DetSpy_Reset(void);
uint32           DetSpy_Count(void);
DetSpy_EntryType DetSpy_Last(void);

#endif /* DET_H */
