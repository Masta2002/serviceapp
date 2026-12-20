#ifndef __gstplayer_h
#define __gstplayer_h
#include <atomic>
#include <cstdlib>
#include <lib/base/eerror.h>
#include "extplayer.h"
#include "common.h"

extern const std::string GST_DOWNLOAD_BUFFER_PATH;
extern const std::string GST_RING_BUFFER_MAXSIZE;
extern const std::string GST_BUFFER_SIZE;
extern const std::string GST_BUFFER_DURATION;
extern const std::string GST_VIDEO_SINK;
extern const std::string GST_AUDIO_SINK;
extern const std::string GST_AUDIO_TRACK_IDX;
extern const std::string GST_SUBTITLE_ENABLED;
extern const std::string GST_KEY;
extern const std::string GST_PLAYBIN3;
extern const std::string GST_GRAPHIC_SUBS;
extern const std::string GST_LOG;

/* the window gstplayer2 scales picture subtitles for (-W <W>x<H>), the one of
 * exteplayer3 (eServiceApp shows both pages the same way) */
#define GST_GRAPHIC_SUB_WINDOW "1280x720"

class GstPlayerOptions : public IOption
{
public:
	GstPlayerOptions();
	SettingMap &GetSettingMap();

	int update(const std::string &, const std::string &);
	void print() const;

	/* what the installed gstplayer2 reported in GSTPLAYER_EXTENDED (the
	 * plugin detects it at load): it ends with its usage text on an option
	 * it does not know, so --key and --playbin3 go only to one that has them */
	int version = 0;       // "version", 0 unknown (an old gstplayer)
	bool drmKey = false;   // "drmkey": --key kid:key
	bool playbin3 = false; // "playbin3": --playbin3
	bool gsub = false;     // "gsub" (10037): picture subtitles, -G <dir> -W <W>x<H>
	/* "Player log" (10029): --log <file> -L <GStreamer debug level>, the
	 * file is the GST_LOG entry; 0 off */
	int logLevel = 0;
private:
	SettingMap settingMap;
};

class GstPlayer: public PlayerApp, public BasePlayer
{
	GstPlayerOptions mPlayerOptions;
	/* GSTPLAYER_EXTENDED "version" of the running gstplayer2, before it is
	 * sent the one the plugin detected; written by the backend thread */
	std::atomic<int> mVersion{0};
	// "seekms" in GSTPLAYER_EXTENDED: gf<s.ms>
	std::atomic<bool> mSeekMs{false};
	// a fatal GST_ERROR was passed on for this player (backend thread)
	bool mErrorReported = false;
	// picture subtitles: the PNG directory of this player (-G), empty: off
	std::string mGraphicSubDir;
	void removeGraphicSubDir();
	void handleJsonOutput(cJSON* json);
	void handleProcessStopped(int retval);
	std::vector<std::string> buildCommand();
public:
	GstPlayer(GstPlayerOptions& options);
	~GstPlayer();
	int start(eMainloop *context);
	void setLogOutput(bool on){ mLogOutput = on; }
	int sendStop();
	int sendForceStop();
	int sendKill();
	int sendPause();
	int sendResume();
	int sendFastForward(int speed);
	int sendUpdateLength();
	int sendUpdatePosition();
	int sendUpdateAudioTracksList();
	int sendUpdateAudioTrackCurrent();
	int sendAudioSelectTrack(int trackId);
	int sendUpdateSubtitleTracksList();
	int sendUpdateSubtitleTrackCurrent();
	int sendSubtitleSelectTrack(int trackId);
	int sendSubtitleDisable();
	int sendSeekTo(int seconds);
	int sendSeekToMs(int mseconds);
	int sendSeekRelative(int seconds);
};
#endif
