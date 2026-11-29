#pragma once
// Modbus TCP (port 502) for new Deye loggers (serial "D…", 11 digits) that have no Solarman protocol on 8899.
// In such a logger's web settings: Network Settings → Link2 → Enable, Protocol "Modbus Tcp", Mode "Setting",
// Port 502 (Link1 "Deye MQTTS" stays, so the Deye cloud keeps working). Checked 2026-11-29: the port opens.
// READ ONLY: function 0x03 only. Write functions (0x06/0x10) are not here and never will be.
#include <stddef.h>
#include <stdint.h>

namespace mbtcp {

constexpr size_t REQUEST_LEN = 12;  // MBAP 7 + function 1 + address 2 + count 2

// "Read count holding registers starting at reg". Returns the length (REQUEST_LEN).
size_t buildReadRequest(uint8_t* out, uint16_t transaction, uint8_t unit, uint16_t reg, uint16_t count);

enum class Result { Ok, Incomplete, BadFrame, WrongTransaction, ModbusException };

// How many bytes the frame in buf takes (0 — not known yet, fewer than 6 bytes).
size_t frameLength(const uint8_t* buf, size_t len);

Result parseReadResponse(const uint8_t* frame, size_t len, uint16_t transaction, uint8_t unit, uint16_t count,
                         uint16_t* values);

const char* resultName(Result r);

}  // namespace mbtcp
