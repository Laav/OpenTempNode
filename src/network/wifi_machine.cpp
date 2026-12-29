#include "network/wifi_machine.h"

#include <algorithm>

namespace otn {

void WifiMachine::configure(const std::string& ssid, const std::string& password, uint32_t now) {
  test_ = WifiTest::None;
  restoring_ = false;
  previousPassword_.clear();
  use(ssid, password, now);
}

void WifiMachine::use(const std::string& ssid, const std::string& password, uint32_t now) {
  ssid_ = ssid;
  password_ = password;
  lastFail_ = WifiFail::None;
  if (scanBusy()) finishScan(WifiScan::Failed, now);
  reconnect(now);
}

void WifiMachine::setSpare(const std::string& ssid, const std::string& password, uint32_t now) {
  if (ssid == spareSsid_ && password == sparePassword_) return;
  spareSsid_ = ssid;
  sparePassword_ = password;
  if (onSpare_) reconnect(now);
}

void WifiMachine::reconnect(uint32_t now) {
  if (sta_ != Sta::Off) radio_.staStop();
  onSpare_ = false;
  primaryRetryMs_ = kPrimaryRetryMinMs;
  sta_ = Sta::Off;
  stable_ = false;
  backoffMs_ = kBackoffMinMs;
  outage_ = !ssid_.empty();
  outageMs_ = now;
  if (!ssid_.empty()) startAttempt(now, true);
}

void WifiMachine::startTest(const std::string& ssid, const std::string& password, uint32_t now) {
  // A second change during a test still goes back to the settings from before the first one.
  if (test_ != WifiTest::Running) {
    testHasPrevious_ = !ssid_.empty();
    previousSsid_ = ssid_;
    previousPassword_ = password_;
  }
  test_ = WifiTest::Running;
  testFail_ = WifiFail::None;
  restoring_ = false;
  ++testId_;
  testMs_ = now;
  use(ssid, password, now);
}

void WifiMachine::startAttempt(uint32_t now, bool mayInterruptSession) {
  attemptProtected_ = mayInterruptSession;
  attemptMs_ = now;
  sta_ = Sta::Trying;
  ++attempts_;
  radio_.staBegin(onSpare_ ? spareSsid_ : ssid_, onSpare_ ? sparePassword_ : password_, apActive_);
}

// Not a lost connection: the spare worked, but the normal network is preferred.
void WifiMachine::tryPrimary(uint32_t now) {
  radio_.staStop();
  onSpare_ = false;
  primaryRetryMs_ = std::min<uint32_t>(primaryRetryMs_ * 2, kPrimaryRetryMaxMs);
  stable_ = false;
  outage_ = true;
  outageMs_ = now;
  listener_.onWifiEvent(WifiEvent::TryPrimary, 0);
  startAttempt(now, true);
}

// Gives the radio back to the hotspot or a scan without counting it as a failed attempt.
void WifiMachine::postponeAttempt(uint32_t now) {
  radio_.staStop();
  sta_ = Sta::Backoff;
  nextAttemptMs_ = now + (apActive_ ? kBackoffMinMs : kQuickRetryMs);
}

void WifiMachine::endAttempt(WifiFail fail, uint32_t now) {
  radio_.staStop();
  sta_ = Sta::Backoff;
  lastFail_ = fail;
  attemptProtected_ = false;
  if (!apActive_ || test_ == WifiTest::Running) {
    if (test_ != WifiTest::Running) onSpare_ = !onSpare_ && hasSpare();
    nextAttemptMs_ = now + kQuickRetryMs;
    return;
  }
  // With the hotspot on, both networks get their turn before the next, longer pause
  onSpare_ = !onSpare_ && hasSpare();
  if (onSpare_) {
    nextAttemptMs_ = now + kQuickRetryMs;
    return;
  }
  const uint32_t maxJitter = std::min<uint32_t>(backoffMs_ / 4, 15000);
  nextAttemptMs_ = now + backoffMs_ + radio_.random() % (maxJitter + 1);
  backoffMs_ = std::min<uint32_t>(backoffMs_ * 2, kBackoffMaxMs);
}

bool WifiMachine::sessionActive(uint32_t now) const {
  return apActive_ && session_ && now - sessionLastMs_ < kSessionIdleMs;
}

void WifiMachine::noteApActivity(uint32_t now) {
  if (!apActive_) return;
  if (!sessionActive(now)) sessionStartMs_ = now;
  session_ = true;
  sessionLastMs_ = now;
  // Requests are handled outside step(), and an upload keeps the main loop busy for minutes: stop a
  // searching radio right now. Once associated, both sides share a channel and nothing is gained.
  if (sta_ == Sta::Trying && !attemptProtected_ && radio_.staLink() != WifiLink::Associated) {
    postponeAttempt(now);
  }
}

bool WifiMachine::attemptMustWait(uint32_t now) const {
  if (scanBusy()) return true;
  if (!apActive_ || test_ == WifiTest::Running) return false;
  if (sessionActive(now)) return now - sessionStartMs_ < kSessionMaxMs;
  return clients_ > 0 && now - clientsMs_ < kClientGraceMs;
}

void WifiMachine::step(uint32_t now) {
  stepClients(now);
  stepScan(now);
  stepSta(now);
  stepTest(now);
  stepAp(now);
}

void WifiMachine::stepClients(uint32_t now) {
  const uint8_t n = apActive_ ? radio_.apClients() : 0;
  if (n > clients_) clientsMs_ = now;
  clients_ = n;
  if (session_ && !sessionActive(now)) session_ = false;
  // Keeps the comparison valid for a client that stays connected for weeks
  if (clients_ > 0 && now - clientsMs_ > kClientGraceMs) clientsMs_ = now - kClientGraceMs;
}

void WifiMachine::stepSta(uint32_t now) {
  if (sta_ == Sta::Off) return;
  const WifiLink link = radio_.staLink();

  if (sta_ == Sta::Up) {
    if (link == WifiLink::Up) {
      if (!stable_ && now - upMs_ >= kStableMs) {
        stable_ = true;
        outage_ = false;
        backoffMs_ = kBackoffMinMs;
        if (!onSpare_) primaryRetryMs_ = kPrimaryRetryMinMs;
      }
      // Not during a request or a scan, and not while somebody uses the hotspot
      if (onSpare_ && stable_ && now - upMs_ >= primaryRetryMs_ && !apActive_ && !radioBusy_ &&
          !scanBusy()) {
        tryPrimary(now);
      }
      return;
    }
    ++disconnects_;
    lastFail_ = WifiFail::Lost;
    sta_ = Sta::Backoff;
    nextAttemptMs_ = now + kQuickRetryMs;
    if (!outage_) {
      outage_ = true;
      outageMs_ = now;
    }
    // A network that keeps dropping the connection is no better than one that is gone
    if (!stable_ && test_ != WifiTest::Running) onSpare_ = !onSpare_ && hasSpare();
    stable_ = false;
    listener_.onWifiEvent(WifiEvent::Lost, 0);
    return;
  }

  if (sta_ == Sta::Backoff) {
    if (!reached(now, nextAttemptMs_)) return;
    if (attemptMustWait(now)) {
      nextAttemptMs_ = now;  // Stays due, also when the wait takes weeks
      return;
    }
    const bool overdue = sessionActive(now);
    if (overdue) sessionStartMs_ = now;
    startAttempt(now, overdue || test_ == WifiTest::Running);
    return;
  }

  const uint32_t elapsed = now - attemptMs_;
  if (link == WifiLink::Up && elapsed >= kSettleMs) {
    sta_ = Sta::Up;
    upMs_ = now;
    stable_ = false;
    everConnected_ = true;
    restoring_ = false;
    attemptProtected_ = false;
    lastFail_ = WifiFail::None;
    listener_.onWifiEvent(WifiEvent::Connected, apActive_ ? 1 : 0);
    return;
  }
  sta_ = link == WifiLink::Associated ? Sta::WaitingForIp : Sta::Trying;
  if (elapsed >= kMinAttemptMs && link == WifiLink::NoSsid) {
    endAttempt(WifiFail::NoSsid, now);
  } else if (elapsed >= kMinAttemptMs && link == WifiLink::AuthFailed) {
    endAttempt(WifiFail::AuthFailed, now);
  } else if (elapsed >= (link == WifiLink::Associated ? kAttemptWithIpMs : kAttemptMs)) {
    endAttempt(link == WifiLink::Associated ? WifiFail::NoIp : WifiFail::Timeout, now);
  }
}

void WifiMachine::stepTest(uint32_t now) {
  if (test_ != WifiTest::Running) return;
  if (sta_ == Sta::Up) {
    if (now - upMs_ < kTestStableMs) return;
    test_ = WifiTest::Ok;
    previousPassword_.clear();
    listener_.onWifiEvent(WifiEvent::TestOk, 0);
    return;
  }
  // Report after an attempt has ended, so that the reason is known
  if (sta_ != Sta::Backoff || now - testMs_ + kMinAttemptMs < kTestMs) return;
  test_ = WifiTest::Failed;
  testFail_ = lastFail_;
  listener_.onWifiEvent(WifiEvent::TestFailed, testHasPrevious_ ? 1 : 0);
  if (testHasPrevious_) {
    use(previousSsid_, previousPassword_, now);
    previousPassword_.clear();
    restoring_ = true;
  }
}

bool WifiMachine::requestScan(uint32_t now) {
  if (test_ == WifiTest::Running) return false;
  if (scanBusy()) return true;
  scan_ = WifiScan::Waiting;
  scanMs_ = now;
  return true;
}

void WifiMachine::finishScan(WifiScan result, uint32_t now) {
  if (scan_ == WifiScan::Running && result == WifiScan::Failed) radio_.scanStop();
  scan_ = result;
  scanMs_ = now;
  // Leave the hotspot's channel alone while the user picks a network
  if (apActive_ && sta_ == Sta::Backoff && !reached(nextAttemptMs_, now + kBackoffMinMs)) {
    nextAttemptMs_ = now + kBackoffMinMs;
  }
}

void WifiMachine::stepScan(uint32_t now) {
  if (scan_ == WifiScan::Waiting) {
    if (radioBusy_ && now - scanMs_ < kScanWaitMs) return;
    if (attempting()) postponeAttempt(now);
    scanMs_ = now;
    if (radio_.scanStart()) {
      scan_ = WifiScan::Running;
    } else {
      finishScan(WifiScan::Failed, now);
    }
  } else if (scan_ == WifiScan::Running) {
    const WifiScan result = radio_.scanPoll();
    if (result == WifiScan::Done || result == WifiScan::Failed) {
      finishScan(result, now);
    } else if (now - scanMs_ >= kScanMs) {
      finishScan(WifiScan::Failed, now);
    }
  }
}

uint32_t WifiMachine::msUntilApStop(uint32_t now) const {
  if (!apActive_ || sta_ != Sta::Up) return 0;
  const uint32_t upFor = now - upMs_;
  uint32_t keep = clients_ > 0 ? kLingerWithClientMs : kStableMs;
  if (sessionActive(now)) {
    keep = std::min<uint32_t>(std::max<uint32_t>(keep, upFor + kSessionIdleMs - (now - sessionLastMs_)),
                              kLingerMaxMs);
  }
  return keep > upFor ? keep - upFor : 1;
}

void WifiMachine::stepAp(uint32_t now) {
  if (ssid_.empty() || (outage_ && sta_ != Sta::Up && test_ != WifiTest::Running &&
                        now - outageMs_ >= (hasSpare() ? kFallbackWithSpareMs : kFallbackAfterMs))) {
    apWanted_ = true;
  }

  if (!apActive_) {
    if (sta_ == Sta::Up) apWanted_ = false;
    if (!apWanted_ || scan_ == WifiScan::Running) return;
    if (apRetryDelayMs_ > 0 && !reached(now, apRetryMs_)) return;
    // A searching station keeps changing channels; let the hotspot start on a quiet radio.
    if (sta_ == Sta::Trying) postponeAttempt(now);
    if (radio_.apStart(sta_ != Sta::Off)) {
      apActive_ = true;
      apFailuresInRow_ = 0;
      apRetryDelayMs_ = 0;
      apCheckMs_ = now;
      clients_ = 0;
      session_ = false;
      listener_.onWifiEvent(WifiEvent::ApStarted, ssid_.empty() ? 1 : 0);
      return;
    }
    ++apFailures_;
    if (apFailuresInRow_ < 255) ++apFailuresInRow_;
    apRetryDelayMs_ = apRetryDelayMs_ == 0 ? kApRetryMinMs
                                           : std::min<uint32_t>(apRetryDelayMs_ * 2, kApRetryMaxMs);
    apRetryMs_ = now + apRetryDelayMs_;
    listener_.onWifiEvent(WifiEvent::ApStartFailed, apFailuresInRow_);
    if (apFailuresInRow_ % kApFailuresBeforeReset == 0) {
      radio_.reset();
      if (sta_ != Sta::Off) {
        sta_ = Sta::Backoff;
        nextAttemptMs_ = apRetryMs_ + kQuickRetryMs;
      }
    }
    return;
  }

  if (sta_ == Sta::Up && msUntilApStop(now) <= 1 && scan_ != WifiScan::Running) {
    if (reached(now, apCheckMs_)) {
      apCheckMs_ = now + kApCheckMs;  // A failed stop is tried again later
      if (radio_.apStop(true)) {
        apActive_ = false;
        apWanted_ = false;
        clients_ = 0;
        session_ = false;
        listener_.onWifiEvent(WifiEvent::ApStopped, 0);
      }
    }
    return;
  }
  if (reached(now, apCheckMs_)) {
    apCheckMs_ = now + kApCheckMs;
    if (!radio_.apHealthy()) {
      apActive_ = false;
      clients_ = 0;
      session_ = false;
      apWanted_ = true;
      listener_.onWifiEvent(WifiEvent::ApVanished, 0);
    }
  }
}

uint32_t WifiMachine::msUntilAttempt(uint32_t now) const {
  return sta_ == Sta::Backoff && !reached(now, nextAttemptMs_) ? nextAttemptMs_ - now : 0;
}

WifiPhase WifiMachine::phase(uint32_t now) const {
  if (test_ == WifiTest::Running) return WifiPhase::TestingConfig;
  if (sta_ == Sta::Up) return WifiPhase::Connected;
  if (restoring_ && !apActive_) return WifiPhase::RestoringConfig;
  if (sta_ == Sta::WaitingForIp) return WifiPhase::WaitingForIp;
  if (sta_ == Sta::Trying) return apActive_ ? WifiPhase::Reconnecting : WifiPhase::Connecting;
  if (sessionActive(now)) return WifiPhase::ApSession;
  if (ssid_.empty()) return apActive_ ? WifiPhase::SetupAp : WifiPhase::NotConfigured;
  if (apActive_) return WifiPhase::FallbackAp;
  return everConnected_ ? WifiPhase::ConnectionLost : WifiPhase::Connecting;
}

}  // namespace otn
