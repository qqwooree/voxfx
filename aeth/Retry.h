#pragma once

#include <juce_core/juce_core.h>

// When thousands of launchers come at once, a server answers "later" to some of them. These wait a little
// longer after every try, each launcher for a slightly different time, so they don't all come back together.
namespace AethRetry
{
    // 403 as well: that is how GitHub answers when one address asks too often
    inline bool isTemporary (int status)
    {
        return status == 403 || status == 408 || status == 425 || status == 429 || status >= 500;
    }

    inline int waitMs (int failures, const juce::StringPairArray& answer = {})
    {
        const int asked = answer.getValue ("Retry-After", {}).getIntValue();
        const double seconds = asked > 0 ? (double) juce::jmin (asked, 60) : (double) (1 << juce::jlimit (0, 4, failures - 1));
        return (int) (1000.0 * seconds * (1.0 + 0.5 * juce::Random::getSystemRandom().nextDouble()));
    }

    // false when it was told to stop
    inline bool wait (int ms, const std::function<bool()>& keepGoing = nullptr)
    {
        for (const auto end = juce::Time::getMillisecondCounterHiRes() + ms; juce::Time::getMillisecondCounterHiRes() < end;)
        {
            if (juce::Thread::currentThreadShouldExit() || (keepGoing != nullptr && ! keepGoing()))
                return false;
            juce::Thread::sleep (50);
        }
        return true;
    }
}
