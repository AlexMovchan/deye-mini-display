#include "modbus_tcp.h"

namespace mbtcp {

size_t buildReadRequest(uint8_t* out, uint16_t transaction, uint8_t unit, uint16_t reg, uint16_t count) {
  out[0] = transaction >> 8;
  out[1] = transaction & 0xFF;
  out[2] = 0;  // protocol id: Modbus = 0
  out[3] = 0;
  out[4] = 0;  // length: unit + PDU = 6
  out[5] = 6;
  out[6] = unit;
  out[7] = 0x03;  // read holding registers — the only function we ever send
  out[8] = reg >> 8;
  out[9] = reg & 0xFF;
  out[10] = count >> 8;
  out[11] = count & 0xFF;
  return REQUEST_LEN;
}

size_t frameLength(const uint8_t* buf, size_t len) {
  if (len < 6) return 0;
  return 6 + ((size_t)buf[4] << 8 | buf[5]);
}

Result parseReadResponse(const uint8_t* f, size_t len, uint16_t transaction, uint8_t unit, uint16_t count,
                         uint16_t* values) {
  size_t flen = frameLength(f, len);
  if (!flen || len < flen) return Result::Incomplete;
  if (f[2] || f[3] || flen < 9) return Result::BadFrame;
  if (((uint16_t)f[0] << 8 | f[1]) != transaction) return Result::WrongTransaction;
  if (f[6] != unit) return Result::BadFrame;
  if (f[7] == (0x03 | 0x80)) return Result::ModbusException;
  if (f[7] != 0x03 || f[8] != count * 2 || flen != 9 + (size_t)count * 2) return Result::BadFrame;
  for (uint16_t i = 0; i < count; i++) values[i] = (uint16_t)f[9 + 2 * i] << 8 | f[10 + 2 * i];
  return Result::Ok;
}

const char* resultName(Result r) {
  switch (r) {
    case Result::Ok: return "ok";
    case Result::Incomplete: return "неповний кадр";
    case Result::BadFrame: return "кадр не той";
    case Result::WrongTransaction: return "чужа відповідь";
    case Result::ModbusException: return "помилка Modbus";
  }
  return "?";
}

}  // namespace mbtcp
