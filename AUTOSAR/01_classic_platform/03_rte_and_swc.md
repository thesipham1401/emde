# Classic Platform 03 — RTE, Software Components & the VFB

## 1. Software Components (SWCs)
An **SWC** is the unit of application functionality. It is hardware-independent and communicates only through **ports**. Types:
- **Application SWC** — pure functionality, no hardware knowledge.
- **Sensor/Actuator SWC** — logically close to a sensor or actuator; still uses ports, but is placed near the I/O it serves.
- **Parameter / Calibration SWC** — supplies calibration constants.
- **Service SWC / ECU Abstraction / Complex Device Driver SWC** — proxies to BSW services.
- **Composition** — not a real component; a container that groups SWCs and wires their ports. Compositions nest to build the whole system.

Inside an SWC, behavior is implemented by **Runnables** — C functions that the RTE calls. A runnable is triggered by **RTE events**: a timing event (period), a data-received event, an operation-invoked event, a mode switch, etc. The mapping of runnables to OS tasks is decided at configuration time.

## 2. Ports and interfaces
A port is an **interaction point**. Every port has a direction and a **port interface** type:

- **Sender-Receiver (S/R):** data-oriented, like a signal. A **P-Port** (provide) sends; an **R-Port** (require) receives. Communication is implicit (no handshake); receivers get the last value or a queued history. Used for continuous signals (speed, temperature).
- **Client-Server (C/S):** operation-oriented, like a function call. The **server** provides an operation (P-Port); the **client** calls it (R-Port). Can be synchronous (blocking) or asynchronous. Used for services (e.g. "read DTC").
- Others: **Mode-Switch** (communicate mode changes), **NV-Data** (access NvM blocks as ports), **Parameter** (calibration), **Trigger** (event pulses).

Mental model: S/R = a mailbox of data; C/S = a remote procedure call.

## 3. The Virtual Function Bus and the RTE
At design time you wire SWC ports together on the **VFB** without caring about location. The **RTE** is the generated code that realizes the VFB for one specific ECU. What the RTE does:
- Routes S/R data between runnables (intra-ECU: a copy or buffer; inter-ECU: hands off to the COM stack).
- Dispatches C/S calls (local direct call, or via COM for remote servers).
- Triggers runnables on RTE events and enforces data consistency (`Rte_Read`, `Rte_Write`, `Rte_Call`, `Rte_Send`, `Rte_Receive`, `Rte_IRead/IWrite` for implicit access).
- Provides the OS tasks' bodies that call the runnables in the configured order.

RTE generation happens in two steps: **RTE Contract phase** (generates the `Rte_<SWC>.h` application header so SWC code can be compiled independently of the rest of the system) and **RTE Generation phase** (generates the full `Rte.c` once the whole ECU is configured).

## 4. RTE API cheat lines
```c
Std_ReturnType Rte_Read_<port>_<elem>(DataType *value);   // S/R receive (explicit)
Std_ReturnType Rte_Write_<port>_<elem>(DataType value);   // S/R send (explicit)
DataType       Rte_IRead_<runnable>_<port>_<elem>(void);  // S/R implicit read (coherent copy)
void           Rte_IWrite_<runnable>_<port>_<elem>(DataType v); // implicit write
Std_ReturnType Rte_Call_<port>_<op>(args...);             // C/S client call
Std_ReturnType Rte_Send_<port>_<elem>(DataType value);    // S/R queued send
```
Explicit access reads/writes immediately; implicit access works on coherent copies taken at runnable start and flushed at end (prevents mid-runnable data changes).

## 5. Internal behavior mapping (the config that ties it together)
1. Define SWC types, ports, and interfaces (data types, operations).
2. Define **Internal Behavior**: runnables, the RTE events that trigger them, and their data/operation access points.
3. Build **Compositions**, connecting P-Ports to R-Ports.
4. Map SWCs to ECUs (**System Description → ECU extract**).
5. Map runnables to **OS tasks** and assign priorities.
6. Generate RTE. Compile SWC code + RTE + BSW into the ECU image.

## Self-check
1. What triggers a runnable, and who calls it?
2. Contrast Sender-Receiver and Client-Server, and give an automotive example of each.
3. Why are there two RTE generation phases?
4. What is the practical difference between `Rte_Read` and `Rte_IRead`?
