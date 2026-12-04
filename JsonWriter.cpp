#include "JsonWriter.h"

void JsonWriter::beginObject() {
  beforeValue_();
  out_ += '{';
  first_ = true;
}

void JsonWriter::endObject() {
  out_ += '}';
}

void JsonWriter::beginArray() {
  beforeValue_();
  out_ += '[';
  first_ = true;
}

void JsonWriter::endArray() {
  out_ += ']';
}

void JsonWriter::key(const char* k) {
  beforeValue_();
  out_ += '"';
  out_ += escape_(k);
  out_ += "\":";
  first_ = true;  // after a key, the next call is the value
}

void JsonWriter::valueBool(bool v) {
  beforeValue_();
  out_ += v ? "true" : "false";
}

void JsonWriter::valueInt(long v) {
  beforeValue_();
  out_ += String(v);
}

void JsonWriter::valueUInt(unsigned long v) {
  beforeValue_();
  out_ += String(v);
}

void JsonWriter::valueFloat(float v, uint8_t decimals) {
  beforeValue_();
  if (isnan(v)) {
    out_ += "null";
    return;
  }
  out_ += String(v, decimals);
}

void JsonWriter::valueString(const char* v) {
  beforeValue_();
  out_ += '"';
  out_ += escape_(v);
  out_ += '"';
}

void JsonWriter::valueString(const String& v) {
  valueString(v.c_str());
}

void JsonWriter::raw(const char* json) {
  beforeValue_();
  out_ += json;
}

void JsonWriter::beforeValue_() {
  if (!first_) out_ += ',';
  first_ = false;
}

String JsonWriter::escape_(const char* s) {
  String r;
  for (size_t i = 0; s[i] != '\0'; i++) {
    char c = s[i];
    switch (c) {
      case '"':  r += "\\\""; break;
      case '\\': r += "\\\\"; break;
      case '\n': r += "\\n";  break;
      case '\r': r += "\\r";  break;
      case '\t': r += "\\t";  break;
      default:
        if (c < 0x20) {
          char buf[8];
          snprintf(buf, sizeof(buf), "\\u%04x", (unsigned)c);
          r += buf;
        } else {
          r += c;
        }
    }
  }
  return r;
}
