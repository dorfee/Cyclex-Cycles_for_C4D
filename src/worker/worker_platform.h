  ::cinecycles::platform::Waiter wait_; // Precise short sleep inside ReadExact.
      if (!available) { wait_.Wait(1); continue; }
