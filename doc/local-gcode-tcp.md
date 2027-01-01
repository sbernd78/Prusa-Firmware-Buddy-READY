# Local G-code TCP terminal

> **SECURITY WARNING — UNRESTRICTED PRINTER CONTROL**
>
> This interface provides direct, unrestricted Marlin G-code access. It has **no authentication and no encryption**. Use it **only on a trusted, wired Ethernet network**. **Never use it over Wi-Fi**, and never expose TCP port 9100 to an untrusted network or the Internet.
>
> The firmware does not enforce the wired-only recommendation and does not block Wi-Fi connections. Anyone who can reach the port can send G-code commands, including commands that can move axes, heat components, change printer state or interrupt a print. The network operator is responsible for securing the network and accepting this risk.

## What it provides

The CORE One build exposes a persistent raw TCP connection on port **9100**. It is implemented as a separate virtual Marlin serial port:

- Send G-code lines over the TCP connection.
- Receive Marlin's textual replies, including command output and the normal `ok` response.
- Keep the connection open and issue further commands.
- The TCP channel has its own serial input and response path. It does not mirror Prusa Connect commands or responses.
- G-code execution still uses Marlin's shared command queue. Commands from other active sources can therefore be interspersed in execution order; this terminal does not reserve exclusive printer control.
- One terminal connection is accepted at a time.

The interface is intended for interactive diagnostics and controlled manual commands. Although it can technically receive arbitrary G-code, **do not use it as a print host or as a replacement for the printer's normal print workflow**. It bypasses the coordination and safeguards provided by the normal host workflow.

## Connecting with PuTTY

1. Open PuTTY.
2. Select **Raw** as the connection type.
3. Enter the printer hostname (for example, `prusa-core-one`) or its IP address.
4. Set the port to **9100**.
5. Open the connection. If PuTTY does not display the characters you type, set **Terminal → Local echo → Force on**.
6. Enter a G-code command and press Enter.

For example:

```text
M114
```

Marlin returns its position report followed by `ok`. Other useful read-only queries include `M105` (temperatures) and `M119` (endstop state).

## Network and operational limits

- The listener binds to the printer's available IPv4 network interfaces. It is not restricted to Ethernet by the firmware.
- There is no login, password, TLS, encryption or command whitelist.
- The transport uses bounded buffers. If input or output outruns the firmware, the connection is closed; an incomplete input line is discarded.
- Do not bridge, forward or publish this port beyond the trusted wired LAN.
- If the terminal disconnects, commands already accepted by Marlin may still finish executing; an unterminated final input line is discarded. Replies belonging to a closed terminal session are discarded rather than delivered to a later connection.
- The feature is experimental. Build and verify the firmware on the intended CORE One hardware before relying on it.
