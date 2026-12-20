////////////////////////////////////////////////////////////////////////////////
// Name:      timeout.h
// Purpose:   Declration of class timeout
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <chrono>
#include <mutex>
#include <optional>

namespace wex
{

// Offers a timeout/deadline class. It’s safe to call from multiple threads
class timeout
{
public:
  using clock    = std::chrono::steady_clock;
  using duration = clock::duration;

  /// Constructor, specify the duration time.
  /// Starts the timer.
  explicit timeout(duration duration);

  /// Cancels timr.
  void cancel();

  /// Returns true if timer has expired.
  bool expired() const;

  /// Returns remaining time.
  std::optional<duration> remaining() const;

  /// Resets timer, to start again.
  void reset();

private:
  const duration                   m_duration;
  mutable std::mutex               m_mutex;
  std::optional<clock::time_point> m_deadline;
};
}; // namespace wex
