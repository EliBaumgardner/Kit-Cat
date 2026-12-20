export module KitCat.TestSupport:TestProcessor;

import "Libraries/JuceProcessor.h";
import KitCat.Analysis;
import KitCat.Processor;
import std;

/*
    Helpers for tests that drive a KitCatAudioProcessor. setParameter sets a host parameter the way
    a host does, through setValueNotifyingHost in the parameter's own units, so the processor reads
    the new value at its next block; parameterValue reads one back. pumpMessagesUntil runs the
    message loop (CFRunLoopRunInMode, then Timer::callPendingTimersSynchronously, since
    JUCE_MODAL_LOOPS_PERMITTED is 0) until done() holds or timeoutMilliseconds pass, so a test can
    wait for work CorpusLoader posts back to the message thread; it returns done().
*/

export void  setParameter      (KitCatAudioProcessor& processor, const juce::Identifier& id, float value);
export float parameterValue    (KitCatAudioProcessor& processor, const juce::Identifier& id);
export bool  pumpMessagesUntil (const std::function<bool()>& done, int timeoutMilliseconds = 30000);
