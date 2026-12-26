#pragma once

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <memory>
#include <thread>

namespace overgrow
{

/**
    Knows when a newer Overgrown is out.

    When the plugin's window opens, then once a day while the host stays open, it reads one small public
    page: { "version": "0.3.0" } on the website, or for the betas GitHub's list of releases. Nothing about
    you, your Mac or your music is sent, nothing is downloaded, and if the answer makes no sense or doesn't
    come, nothing is shown.

    Built without OVERGROW_UPDATE_URL it never looks, and neither do the tests and tools.

    One object serves every instance in a host: see shared(). Message thread only.
*/
class Updates
{
public:
    struct Options
    {
        juce::String url;     // what to read; empty = never look
        juce::String page;    // where to get the new version; empty = the page that file sits next to
        juce::String current; // the version this is

        // Left empty except in tests:
        juce::String latest;         // a version that is known to be out
        std::function<double()> now; // in ms; default: a clock that only goes forward

        /** What this build was configured with (see CMakeLists.txt). */
        static Options fromBuild();
    };

    explicit Updates (Options options);
    ~Updates();

    /** The one every plugin instance in this process uses. */
    static std::shared_ptr<Updates> shared();

    /** Call now and then while the window is open. Returns at once. */
    void refresh();
    /** The newer version that is out, or empty. */
    juce::String newer() const;
    /** Where to get it. */
    juce::String page() const;

private:
    void look(); // on the worker thread

    const Options options_;
    juce::String latest_;
    double nextLook_ = 0.0;

    std::unique_ptr<juce::WebInputStream> request_;
    juce::String answer_;          // the worker's until busy_ goes back to false
    std::atomic<bool> busy_ { false };
    std::thread worker_;

    JUCE_DECLARE_NON_COPYABLE (Updates)
};

} // namespace overgrow
