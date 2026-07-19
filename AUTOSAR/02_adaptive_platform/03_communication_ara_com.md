# Adaptive Platform 03 — Communication (`ara::com`, SOME/IP, DDS)

## 1. Service-oriented communication
In Adaptive, applications talk through **services**, not signals. A **service interface** (defined in ARXML) has three kinds of members:
- **Methods** — request/response calls (like Client-Server in Classic). Can be synchronous or return an `ara::core::Future`.
- **Events** — a provider pushes notifications to subscribers (like publish/subscribe; analogous to Sender-Receiver).
- **Fields** — a value with `Get`/`Set` and optional change notification (a hybrid: state you can read, write, and subscribe to).

## 2. The offer / find lifecycle
1. A **skeleton** (server side, generated from the service interface) **offers** a service instance.
2. A **proxy** (client side, generated) **finds** service instances (synchronously or via a handler callback).
3. **Service Discovery** (part of the binding, e.g. SOME/IP-SD) matches offerers and finders at runtime — this is the dynamic piece Classic lacks.
4. The client subscribes to events / calls methods / accesses fields through the proxy.

```cpp
// Server (skeleton)
MyServiceSkeleton skeleton{instanceSpec};
skeleton.OfferService();
skeleton.MyEvent.Send(sample);         // push an event

// Client (proxy)
auto handles = MyServiceProxy::FindService(instanceSpec);
MyServiceProxy proxy{handles[0]};
proxy.MyEvent.Subscribe(depth);
auto future = proxy.MyMethod(arg);     // returns ara::core::Future
auto result = future.get();            // ara::core::Result<Output>
```

## 3. Bindings: SOME/IP and DDS
`ara::com` is a **binding-independent** API. Underneath, the middleware "binding" moves bytes:
- **SOME/IP (Scalable service-Oriented MiddlewarE over IP):** the mainstream automotive binding. Runs over UDP/TCP on Automotive Ethernet. **SOME/IP-SD** handles service discovery (offer, find, subscribe). Serializes methods/events/fields into IP packets. It's also used on the Classic side (via SoAd), which is why SOME/IP is a Foundation-level bridge between the two platforms.
- **DDS (Data Distribution Service):** an alternative data-centric publish/subscribe middleware (OMG standard) supported as a binding, popular where a rich QoS-driven pub/sub bus is wanted.

Because the API is binding-independent, the same application code can be deployed over SOME/IP or DDS by changing the deployment manifest, not the source.

## 4. Deployment: manifests tie it together
The service interface says *what*; the **manifest** says *where and how*:
- **Service Instance Manifest:** maps a service instance to a binding (SOME/IP service ID, event IDs, ports, transport).
- **Execution Manifest:** how the app process starts, its Function Group states, resource limits.
- **Machine Manifest:** the machine's network config, OS resources, IAM policy.

Change deployment (IP address, which ECU offers a service, binding) → edit manifests → no code change.

## 5. Contrast with Classic communication
| | Classic (Com/RTE) | Adaptive (`ara::com`) |
|---|---|---|
| Unit | Signal / PDU | Service (methods/events/fields) |
| Binding | Static COM matrix | SOME/IP or DDS, discovered at runtime |
| Discovery | None (fixed) | Service Discovery |
| API | `Rte_Write/Read/Call` | proxy/skeleton C++ objects |
| Wiring | VFB connectors at build | Offer/Find at runtime |

## Self-check
1. Name the three members of a service interface and their Classic analogues.
2. Walk the offer/find/subscribe lifecycle.
3. What does SOME/IP-SD do, and why is SOME/IP a bridge between Classic and Adaptive?
4. If you need to move a service to a different ECU's IP, what do you change — code or manifest?
