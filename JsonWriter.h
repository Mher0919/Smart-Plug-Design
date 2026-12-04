#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------------------
// Minimal JSON writer. The ESP8266 has no ArduinoJson dependency installed,
// and these payloads are small and fixed, so a tiny builder is used instead.
// ---------------------------------------------------------------------------

class JsonWriter {
 public:
  JsonWriter() : first_(true) {}
  void beginObject();
  void endObject();
  void beginArray();
  void endArray();
  void key(const char* k);
  void valueBool(bool v);
  void valueInt(long v);
  void valueUInt(unsigned long v);
  void valueFloat(float v, uint8_t decimals = 2);
  void valueString(const char* v);
  void valueString(const String& v);
  void raw(const char* json);       // insert raw json (for nested objects)
  const String& str() const { return out_; }
  void clear() { out_ = ""; first_ = true; }

 private:
  String out_;
  bool first_;      // true at the start of the current object/array
  bool needComma_() { return !first_; }
  void beforeValue_();
  static String escape_(const char* s);
};
