////////////////////////////////////////////////////////////////////////////////
// Name:      timeout.cpp
// Purpose:   Timeout/deadline class. It’s safe to call from multiple threads
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include "timeout.h"

wex::timeout::timeout(duration duration)
  : m_duration(duration)
{
  reset();
}

void wex::timeout::cancel()
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_deadline.reset();
}

bool wex::timeout::expired() const
{
  std::lock_guard<std::mutex> lock(m_mutex);
  return m_deadline && clock::now() >= *m_deadline;
}

std::optional<wex::timeout::duration> wex::timeout::remaining() const
{
  std::lock_guard<std::mutex> lock(m_mutex);

  if (!m_deadline)
  {
    return std::nullopt;
  }

  const auto now = clock::now();

  if (now >= *m_deadline)
  {
    return duration::zero();
  }

  return *m_deadline - now;
}

void wex::timeout::reset()
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_deadline = clock::now() + m_duration;
}
