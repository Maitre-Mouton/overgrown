#pragma once

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

namespace overgrow
{

/**
    The free trial and the licence key.

    Everything works during the trial, which starts the first time the plugin's window is opened
    (not when a host scans it). Afterwards Overgrown only lets the original sound through: projects
    still open and play, and a licence key brings the garden back on the spot.

    What this class promises:
      - The sound is never cut during a session. The end of the trial, or a refunded key, only counts
        the next time the plugin is loaded.
      - Unlocking takes the internet once. After that it works offline for good: the key is looked up
        again now and then, and only a clear "no" from the key server, twice and a day apart, takes it
        away. No answer, an outage or a changed server never does.
      - The only things sent are the key and the version of macOS, so buyers can tell their Macs apart.

    Built with OVERGROW_LICENSING=OFF (betas, tests) it is always Open, and touches neither the disk
    nor the network. A beta built with OVERGROW_BETA_ENDS has a last day instead: it is open until then,
    and ends the way a trial does.

    Keys are sold and checked by Polar (https://polar.sh/docs/features/benefits/license-keys). Its
    customer-portal endpoints need no token, so there is no secret in the plugin.

    One object serves every instance in a host: see shared(). Other hosts running at the same time
    notice changes through the file (refresh()).
*/
class Licence
{
public:
    enum class Mode
    {
        Open,      // built without licensing
        Fresh,     // the window was never opened: the trial hasn't started
        Trial,
        TrialOver,
        Licensed,
        Beta,      // free until its last day
        BetaOver
    };

    enum class Edition { Classic, Generative };

    struct Status
    {
        Mode mode = Mode::Open;
        Edition edition = Edition::Classic; // what the key unlocks (Licensed)
        double daysLeft = 0.0;              // Trial, Beta
        juce::String lastDay;               // Beta, BetaOver: "30 June 2027"
        bool locked = false;                // only the original sound comes out
        bool busy = false;                  // asking the key server
        juce::String message;               // how the last request went, in words for the user
        bool failed = false;                // the message is bad news
        juce::String key;                   // Licensed: the key. Else a key from another Mac's file, if any
    };

    struct Reply
    {
        int status = 0; // HTTP status; 0 = no answer (offline, timed out, cancelled)
        juce::String body;
    };

    /** How the key server is reached. post() runs on a worker thread; cancel() makes it return soon. */
    class Transport
    {
    public:
        virtual ~Transport() = default;
        virtual Reply post (const juce::String& url, const juce::String& json) = 0;
        virtual void cancel() {}
    };

    struct Options
    {
        bool enabled = false;
        double trialDays = 7.0;
        juce::String server;                            // "https://api.polar.sh"
        juce::String organisation;                      // Polar organization id
        juce::String classicBenefit, generativeBenefit; // Polar ids of the two licence key benefits
        juce::String buyUrl;                            // for a beta: where the next version will be
        juce::String betaEnds;                          // last day of a free beta, "2027-06-30". Empty = none

        // Left empty except in tests:
        juce::File file;                          // default: defaultFile()
        juce::String machine;                     // ties the file to this Mac; default: its hardware id
        std::shared_ptr<Transport> transport;     // default: the internet
        std::function<juce::int64()> now;         // ms since 1970; default: the system clock

        /** What this build was configured with (see CMakeLists.txt). */
        static Options fromBuild();
    };

    explicit Licence (Options options);
    ~Licence();

    /** The one every plugin instance in this process uses. */
    static std::shared_ptr<Licence> shared();
    /** ~/Library/Application Support/Overgrown/licence.json */
    static juce::File defaultFile();
    /** The key in a piece of copied text ("Your key: ABC-..." works too), or empty. */
    static juce::String findKey (const juce::String& text);

    //==============================================================================
    // Audio thread
    bool isLocked() const noexcept { return locked_.load (std::memory_order_relaxed); }
    /** AI sounds come with the trial and the Generative Edition. */
    bool aiAllowed() const noexcept { return aiAllowed_.load (std::memory_order_relaxed); }

    //==============================================================================
    // Message thread
    Status getStatus() const;
    juce::String getBuyUrl() const { return options_.buyUrl; }

    /** The plugin's window is open: starts the trial if it hasn't. */
    void editorOpened();
    /** Call now and then: picks up what other hosts did (a key unlocked in one unlocks them all). */
    void refresh();

    /** Unlocks this Mac with a key. Returns at once; follow it with getStatus(). */
    void activate (const juce::String& key);
    /** Takes the key off this Mac, so it can be used on another one. */
    void deactivate();

private:
    struct Record
    {
        juce::int64 trialStart = 0; // 0 = not started
        juce::int64 lastSeen = 0;   // latest time the trial has seen, so turning the clock back doesn't help
        bool licensed = false;
        Edition edition = Edition::Classic;
        juce::String key, activation;
        juce::int64 checked = 0;    // when the key server last said yes
        juce::int64 refused = 0;    // when it first said no since then; 0 = it hasn't
    };

    // All of these expect mutex_ to be held.
    juce::int64 now() const;
    Mode mode() const;
    void read();
    void write();
    void startTrial();
    void publish (bool mayLock);
    bool checkIsDue() const;
    void say (const juce::String& message, bool failed);
    void startWorker (std::function<void()> work);

    // On the worker thread, without the mutex.
    Reply ask (const char* action, const juce::String& key, const juce::String& activation);
    void runActivate (const juce::String& key);
    void runDeactivate (const juce::String& key, const juce::String& activation);
    void runCheck (const juce::String& key, const juce::String& activation);
    bool editionOf (const juce::var& licenceKey, Edition& edition) const;

    juce::String seal (const juce::StringArray& fields) const;

    Options options_;
    juce::int64 betaEnd_ = 0; // when the beta's last day is over; 0 = it never is
    mutable std::mutex mutex_;
    Record record_;
    juce::Time fileTime_;
    juce::int64 fileSize_ = -1;
    bool busy_ = false;
    juce::String message_;
    bool failed_ = false;
    std::thread worker_;

    std::atomic<bool> locked_ { false };
    std::atomic<bool> aiAllowed_ { true };

    JUCE_DECLARE_NON_COPYABLE (Licence)
};

} // namespace overgrow
