#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------------------
// CloudSync - bridges the plug to the cloud backend (Render / Node).
//
// The plug is behind the user's router, so it can never be reached directly
// from the internet. Instead it POLLS the backend every few seconds:
//   - registers itself once per boot (POST /api/plugs/register)
//   - uploads current telemetry + relay state (POST /api/plugs/poll)
//   - receives any pending relay command and applies it locally
//
// All requests go out over HTTPS (WiFiClientSecure). Certificate verification
// is relaxed by default so the plug works with any host (incl. Render's free
// tier) without bundling a root CA - set CLOUD_INSECURE 0 and provide a
// trusted root to enable verification.
// ---------------------------------------------------------------------------

class CloudSync {
 public:
  void begin();
  void tick(bool staConnected);

  bool lastError() const { return lastError_; }
  unsigned long lastPollOkAt() const { return lastPollOkAt_; }
  void setLastCommandId(unsigned long id);

 private:
  bool register_();
  bool poll_();
  String buildRegisterBody_() const;
  String buildPollBody_() const;
  bool applyCommand_(const String& body);
  bool httpPost_(const String& path, const String& body, String& response);

  bool registered_ = false;
  bool lastError_ = false;
  unsigned long lastCommandId_ = 0;
  unsigned long lastPollOkAt_ = 0;
  unsigned long lastPollMs_ = 0;
  unsigned long nextRetryMs_ = 0;
};

extern CloudSync cloudSync;