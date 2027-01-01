#pragma once

// Starts and services the independent raw TCP G-code terminal.
bool local_gcode_tcp_start();
void local_gcode_tcp_stop();
void local_gcode_tcp_poll();
