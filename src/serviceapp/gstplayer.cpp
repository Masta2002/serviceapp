#include <sstream>
#include <cstdio>

#include <lib/base/eerror.h>
#include "gstplayer.h"

const std::string GST_DOWNLOAD_BUFFER_PATH = "download_buffer_path";
const std::string GST_RING_BUFFER_MAXSIZE  = "ring_buffer_maxsize";
const std::string GST_BUFFER_SIZE          = "buffer_size";
const std::string GST_BUFFER_DURATION      = "buffer_duration";
const std::string GST_VIDEO_SINK           = "video_sink";
const std::string GST_AUDIO_SINK           = "audio_sink";
const std::string GST_AUDIO_TRACK_IDX      = "audio_id";
const std::string GST_SUBTITLE_ENABLED     = "subtitles_enabled";
const std::string GST_KEY                  = "key";      // #sapp_key=kid:key[,kid:key...]
const std::string GST_PLAYBIN3             = "playbin3"; // #sapp_playbin3=1
const std::string GST_GRAPHIC_SUBS         = "graphic_subs"; // -G base directory, set by the plugin only
const std::string GST_LOG                  = "log";          // --log file of the "Player log", set by the plugin only

/* first gstplayer2 that switches subtitles off with s-1 and sends the track
 * details of exteplayer3 v188 */
#define GSTPLAYER2_10026 10026
/* first gstplayer2 with a log file of its own (--log, -L level) */
#define GSTPLAYER2_10029 10029
/* first gstplayer2 that reports the start / end of winding (PLAYBACK_TRICK_END) */
#define GSTPLAYER2_10036 10036

GstPlayerOptions::GstPlayerOptions()
{
	settingMap[GST_DOWNLOAD_BUFFER_PATH] = SettingEntry("-p", "string");
	settingMap[GST_RING_BUFFER_MAXSIZE]  = SettingEntry("-r", "int");
	settingMap[GST_BUFFER_SIZE]          = SettingEntry("-s", 8*1024, "int");
	settingMap[GST_BUFFER_DURATION]      = SettingEntry("-d", 0, "int");
	settingMap[GST_VIDEO_SINK]           = SettingEntry("-v", "string");
	settingMap[GST_AUDIO_SINK]           = SettingEntry("-a", "string");
	settingMap[GST_AUDIO_TRACK_IDX]      = SettingEntry("-i", "int");
	settingMap[GST_SUBTITLE_ENABLED]     = SettingEntry("-e", true, "bool");
	/* "drmkey": CENC keys, one --key each, as exteplayer3 */
	settingMap[GST_KEY]                  = SettingEntry("--key", "keylist");
	/* "playbin3": play with playbin3 instead of playbin */
	settingMap[GST_PLAYBIN3]             = SettingEntry("--playbin3", "bool");
	/* "gsub": picture subtitles as PNG files, -G <dir> -W <W>x<H>. Own type:
	 * update() does not take it, a url cannot point it elsewhere */
	settingMap[GST_GRAPHIC_SUBS]         = SettingEntry("-G", "subdir");
	/* "Player log": the JSON lines and GStreamer's debug output in a file of
	 * gstplayer2's own (10029). Own type: a url cannot set it */
	settingMap[GST_LOG]                  = SettingEntry("--log", "logfile");
}

SettingMap &GstPlayerOptions::GetSettingMap()
{
	return settingMap;
}

int GstPlayerOptions::update(const std::string &key, const std::string &val)
{
	int ret = 0;
	if (settingMap.find(key) != settingMap.end())
	{
		SettingEntry &entry = settingMap[key];
		if (entry.getType() == "bool")
		{
			if (val == "1")
				entry.setValue(1);
			else if (val == "0")
				entry.setValue(0);
			else
			{
				eWarning("GstPlayerOptions::update - invalid value '%s' for '%s' setting, allowed values are 0|1", val.c_str(), key.c_str());
				ret = -2;
			}
		}
		else if (entry.getType() == "int")
		{
			char *endptr = NULL;
			int intval = -1;
			intval = strtol(val.c_str(), &endptr , 10);
			if (!*endptr && intval >= 0)
			{
				entry.setValue(intval);
			}
			else
			{
				eWarning("GstPlayerOptions::update - invalid value '%s' for '%s' setting, allowed values are >= 0", val.c_str(), key.c_str());
				ret = -2;
			}
		}
		else if (entry.getType() == "string")
		{
			if (val.empty())
			{
				eWarning("GstPlayerOptions::update - empty string for '%s' setting", key.c_str());
				ret = -2;
			}
			else
			{
				entry.setValue(val);
			}
		}
		else if (entry.getType() == "keylist")
		{
			if (isValidKeyList(val))
				entry.setValue(val);
			else
			{
				eWarning("GstPlayerOptions::update - invalid value for '%s'", key.c_str());
				ret = -2;
			}
		}
	}
	else
	{
		eWarning("GstPlayerOptions::update - not recognized setting '%s'", key.c_str());
		ret = -1;
	}
	return ret;
}

void GstPlayerOptions::print() const
{
	for (SettingIter it(settingMap.begin()); it != settingMap.end(); it++)
	{
		/* the content keys are not logged */
		if (it->first == GST_KEY)
		{
			eDebug(" %-30s = %s", it->first.c_str(), it->second.isSet() ? "(set)" : "(not set)");
			continue;
		}
		std::stringstream ss;
		ss << " %-30s = %s";
		if (it->first == GST_BUFFER_SIZE)
		{
			ss << "KB";
		}
		else if (it->first == GST_BUFFER_DURATION)
		{
			ss << "s";
		}
		eDebug(ss.str().c_str(), it->first.c_str(), it->second.toString().c_str());
	}
	eDebug(" %-30s = %d (drmkey %d, playbin3 %d, gsub %d, log level %d)", "gstplayer2 version", version, drmKey, playbin3, gsub, logLevel);
}

GstPlayer::GstPlayer(GstPlayerOptions& options): PlayerApp(STD_ERROR)
{
	mPlayerOptions = options;
	mVersion = options.version;
	eDebug("GstPlayer::GstPlayer initializing with options:");
	mPlayerOptions.print();
}

GstPlayer::~GstPlayer()
{
	removeGraphicSubDir();
}

void GstPlayer::removeGraphicSubDir()
{
	if (!mGraphicSubDir.empty())
		clearGraphicSubDir(mGraphicSubDir, true);
}

std::vector<std::string> GstPlayer::buildCommand()
{
	std::vector<std::string> args;
	args.push_back("gstplayer2");
	args.push_back(mPath);
	for (std::map<std::string,std::string>::const_iterator i(mHeaders.begin()); i!=mHeaders.end(); i++)
	{
		args.push_back("-H");
		args.push_back(i->first + "=" + i->second);
	}
	for (SettingIter i(mPlayerOptions.GetSettingMap().begin()); i != mPlayerOptions.GetSettingMap().end(); i++)
	{
		if (!i->second.isSet())
		{
			continue;
		}
		/* gstplayer2 does not start with an option it does not know */
		if (i->first == GST_KEY && !mPlayerOptions.drmKey)
		{
			eWarning("GstPlayer::buildCommand - this gstplayer does not take --key, the keys are not passed");
			continue;
		}
		if (i->first == GST_PLAYBIN3 && !mPlayerOptions.playbin3)
		{
			if (i->second.getValueInt())
				eWarning("GstPlayer::buildCommand - this gstplayer does not know --playbin3");
			continue;
		}
		if (i->second.getType() == "bool" && i->second.getValueInt())
		{
			args.push_back(i->second.getAppArg());
		}
		if (i->second.getType() == "keylist")
		{
			appendKeyListArgs(args, i->second.getAppArg(), i->second.getValue());
		}
		if (i->second.getType() == "subdir")
		{
			if (!mPlayerOptions.gsub)
				continue;
			std::string base = i->second.getValue();
			if (!prepareGraphicSubDir(base, mGraphicSubDir))
			{
				eWarning("GstPlayer::buildCommand - graphic subtitle directory '%s' refused", base.c_str());
				continue;
			}
			/* -W is one WxH value: -H is an HTTP header of gstplayer2 */
			args.push_back(i->second.getAppArg());
			args.push_back(mGraphicSubDir);
			args.push_back("-W");
			args.push_back(GST_GRAPHIC_SUB_WINDOW);
		}
		if (i->second.getType() == "logfile")
		{
			if (mPlayerOptions.logLevel <= 0 || mVersion < GSTPLAYER2_10029)
				continue;
			/* -L first: --log opens the file at once and names the level
			 * known at that point in its first line */
			args.push_back("-L");
			args.push_back(std::to_string(mPlayerOptions.logLevel));
			args.push_back(i->second.getAppArg());
			args.push_back(i->second.getValue());
		}
		/* buffer duration 0 (the default of the setting): playbin's own 2 s.
		 * "-d 0" is no time limit for queue2, only the size counts: a live
		 * TS fills 8 MB in real time, ~40 s of black picture at 10..50 % */
		if (i->first == GST_BUFFER_DURATION && i->second.getValueInt() <= 0)
		{
			continue;
		}
		if (i->second.getType() == "int" || i->second.getType() == "string")
		{
			/* option and value as two arguments: as one ("-v dvbvideosinkexp")
			 * getopt saw the value with a leading space, the experimental
			 * sink never took effect */
			args.push_back(i->second.getAppArg());
			args.push_back(i->second.getValue());
		}
	}

	return args;
}
int GstPlayer::start(eMainloop* context)
{
	mErrorReported = false;
	return processStart(context);
}

int GstPlayer::sendStop(){ return processSend(std::string("q\n"));}
int GstPlayer::sendForceStop(){ processKill(); return 0;}
int GstPlayer::sendKill(){ processForceKill(); return 0;}
int GstPlayer::sendPause(){ return processSend(std::string("p\n"));}
int GstPlayer::sendResume(){ return processSend(std::string("c\n"));}

/* fast forward f<n> / rewind b<n>: gstplayer2 runs them as keyframe seeks on
 * a timer (10026) and reports the start / end (10036, PLAYBACK_TRICK_END,
 * canWind). An older one took "b<n>" for a seek to 0 and changed the rate on
 * "f<n>", which the dvb sinks do not follow: it is not sent to it, enigma2
 * winds with seeks itself. */
int GstPlayer::sendFastForward(int speed)
{
	if (mVersion < GSTPLAYER2_10036)
		return -1;
	std::stringstream sstm;
	if (speed < 0)
		sstm << "b" << -speed << std::endl;
	else
		sstm << "f" << speed << std::endl;
	return processSend(sstm.str());
}
int GstPlayer::sendUpdateLength(){ return processSend(std::string("l\n"));}
int GstPlayer::sendUpdatePosition(){ return processSend(std::string("j\n"));}
int GstPlayer::sendUpdateAudioTracksList(){ return processSend(std::string("al\n"));}
int GstPlayer::sendUpdateAudioTrackCurrent(){ return processSend(std::string("ac\n"));}

int GstPlayer::sendAudioSelectTrack(int trackId)
{
	std::stringstream sstm;
	sstm << "a" << trackId << std::endl;
	return processSend(sstm.str());
}

int GstPlayer::sendUpdateSubtitleTracksList(){ return processSend(std::string("sl\n"));}
int GstPlayer::sendUpdateSubtitleTrackCurrent(){ return processSend(std::string("sc\n"));}

int GstPlayer::sendSubtitleSelectTrack(int trackId)
{
	std::stringstream sstm;
	sstm << "s" << trackId << std::endl;
	return processSend(sstm.str());
}

/* gstplayer2 10026: s-1 switches the subtitles off (also the closed captions) */
int GstPlayer::sendSubtitleDisable()
{
	if (mVersion < GSTPLAYER2_10026)
		return -1;
	return processSend(std::string("s-1\n"));
}

int GstPlayer::sendSeekTo(int seconds)
{
	std::stringstream sstm;
	sstm << "gc" << seconds << std::endl;
	return processSend(sstm.str());
}

/* "seekms": gf takes a fraction and has not the 10 s limit before the end of gc */
int GstPlayer::sendSeekToMs(int mseconds)
{
	if (!mSeekMs)
		return sendSeekTo(mseconds / 1000);
	if (mseconds < 0)
		mseconds = 0;
	char buf[32];
	snprintf(buf, sizeof(buf), "gf%d.%03d\n", mseconds / 1000, mseconds % 1000);
	return processSend(std::string(buf));
}

int GstPlayer::sendSeekRelative(int seconds)
{
	std::stringstream sstm;
	sstm << "kc" << seconds << std::endl;
	return processSend(sstm.str());
}

void GstPlayer::handleProcessStopped(int retval)
{
	/* gstplayer2 exit codes as exteplayer3: 0 end or stop, 1 usage (an
	 * option it does not know) or an abort after the open, 10 the open
	 * failed (a GST_ERROR came before), 11 stop during the open. A death
	 * by a signal (128 + n) is an error and not the end of the stream.
	 * Older gstplayer versions end with 0 or a signal. */
	if (retval == 10 && !mErrorReported)
		eWarning("GstPlayer::handleProcessStopped - the stream could not be opened (exit code 10)");
	else if (retval == 1)
		eWarning("GstPlayer::handleProcessStopped - gstplayer ended with exit code 1 (options not accepted or abort)");
	/* no more pictures come: the files still there are not needed any more */
	removeGraphicSubDir();
	recvStopped(retval);
}

/* GST_ERROR as an error code eServiceApp knows (isPermanentPlayerError):
 * the HTTP status as FFmpeg's FFERRTAG, a missing file or no access as
 * -errno; -1 for the others */
static int gstErrorCode(const std::string &domain, int code, int http)
{
	switch (http)
	{
		case 400: return SAPP_FFERRTAG(0xF8, '4', '0', '0');
		case 401: return SAPP_FFERRTAG(0xF8, '4', '0', '1');
		case 403: return SAPP_FFERRTAG(0xF8, '4', '0', '3');
		case 404: return SAPP_FFERRTAG(0xF8, '4', '0', '4');
		default:
			if (http > 400 && http < 500)
				return SAPP_FFERRTAG(0xF8, '4', 'X', 'X');
			if (http >= 500 && http < 600)
				return SAPP_FFERRTAG(0xF8, '5', 'X', 'X');
			break;
	}
	if (domain == "resource")
	{
		/* GstResourceError: 3 NOT_FOUND, 15 NOT_AUTHORIZED */
		if (code == 3)
			return -2;  // ENOENT
		if (code == 15)
			return -13; // EACCES
	}
	return -1;
}

void GstPlayer::handleJsonOutput(cJSON *json)
{
	if (!json->child)
	{
		return;
	}
	const char *key = json->child->string;
	if (!key)
		return;
	cJSON* value = cJSON_GetObjectItem(json, key);

	if (!strcmp(key, "GSTPLAYER_EXTENDED"))
	{
		mVersion = cJsonGetInt(value, "version", 0);
		mSeekMs = cJsonGetInt(value, "seekms") != 0;
		/* 10036 winds forwards and backwards itself and reports the start /
		 * end (PLAYBACK_TRICK_END), as exteplayer3 with "trick" */
		mCanWind = mVersion >= GSTPLAYER2_10036;
		eDebug("GstPlayer::handleJsonOutput - gstplayer version %d, seekms %d, wind %d", (int)mVersion, (int)mSeekMs, (int)mCanWind);
	}
	else if (!strcmp(key, "PLAYBACK_PLAY"))
	{
		if (!cJsonGetInt(value, "sts"))
		{
			recvStarted(0);
		}
	}
	else if (!strcmp(key, "PLAYBACK_INFO") || !strcmp(key, "PLAYBIN") || !strcmp(key, "PLAYBACK_OPEN"))
	{
		/* state, the pipeline (playbin / playbin3), the first preroll: the
		 * start comes with PLAYBACK_PLAY, a failed open with GST_ERROR */
	}
	else if (!strcmp(key, "v_c"))
	{
		videoStream v;
		v.id = cJsonGetInt(value, "id");
		v.description = cJsonGetStr(value, "e");
		v.language_code = cJsonGetStr(value, "n");
		v.width = cJsonGetInt(value, "w");
		v.height = cJsonGetInt(value, "h");
		v.framerate = cJsonGetInt(value, "f");

		// this would crash if somebody was using older version
		// of gstplayer where progressive was not passed
		cJSON *progressive = value ? cJSON_GetObjectItem(value, "p") : NULL;
		if (progressive != NULL && progressive->type == cJSON_Number && progressive->valueint >= 0)
		{
			v.progressive = progressive->valueint;
		}
		/* gstplayer2 10026: HDR, profile@level, bit depth, aspect ratio */
		cJsonReadVideoExtras(value, v);
		recvVideoTrackCurrent(0, v);
	}
	else if (!strcmp(key, "a_s"))
	{
		if (!cJsonGetInt(value, "sts"))
		{
			int s = cJsonGetInt(value, "id");
			recvAudioTrackSelected(0, s);
			return;
		}
		recvAudioTrackSelected(1, -1);
	}
	else if (!strcmp(key, "a_c"))
	{
		audioStream a;
		a.id = cJsonGetInt(value, "id");
		a.description = cJsonGetStr(value, "e");
		a.language_code = cJsonGetStr(value, "n");
		cJsonReadAudioExtras(value, a);
		recvAudioTrackCurrent(0, a);
	}
	else if (!strcmp(key, "a_l"))
	{
		std::vector<audioStream> streams;
		for (int i=0; i<cJSON_GetArraySize(value); i++)
		{
			cJSON *subitem=cJSON_GetArrayItem(value,i);
			audioStream a;
			a.id = cJsonGetInt(subitem, "id");
			a.description = cJsonGetStr(subitem, "e");
			a.language_code = cJsonGetStr(subitem, "n");
			cJsonReadAudioExtras(subitem, a);
			streams.push_back(a);
		}
		recvAudioTracksList(0, streams);
	}
	else if (!strcmp(key, "s_s"))
	{
		if (!cJsonGetInt(value, "sts"))
		{
			int s = cJsonGetInt(value, "id");
			recvSubtitleTrackSelected(0, s);
			return;
		}
		recvSubtitleTrackSelected(1, -1);
	}
	else if (!strcmp(key, "s_c"))
	{
		subtitleStream s;
		s.id = cJsonGetInt(value, "id");
		s.description = cJsonGetStr(value, "e");
		s.language_code = cJsonGetStr(value, "n");
		cJsonReadSubtitleExtras(value, s);
		recvSubtitleTrackCurrent(0, s);
	}
	else if (!strcmp(key, "s_l"))
	{
		std::vector<subtitleStream> streams;
		for (int i=0; i<cJSON_GetArraySize(value); i++)
		{
			cJSON *subitem=cJSON_GetArrayItem(value,i);
			subtitleStream s;
			s.id = cJsonGetInt(subitem, "id");
			s.description = cJsonGetStr(subitem, "e");
			s.language_code = cJsonGetStr(subitem, "n");
			/* picture subtitles (S_GRAPHIC/PGS, DVB, VOBSUB): without -G
			 * (before 10037, "gsub") gstplayer drops their pages, a selected
			 * one would show nothing (and "Forced only" could pick a forced
			 * PGS track) */
			if (mGraphicSubDir.empty() && s.description.compare(0, 10, "S_GRAPHIC/") == 0)
				continue;
			/* gstplayer2 10033: the forced flag (Matroska) and the title */
			cJsonReadSubtitleExtras(subitem, s);
			streams.push_back(s);
		}
		recvSubtitleTracksList(0, streams);
	}
	else if (!strcmp(key, "PLAYBACK_SUBTITLE"))
	{
		/* text subtitles (-e) and closed captions ("cc":1, pieces that
		 * follow each other without overlap) */
		subtitleMessage s;
		s.start_ms = cJsonGetInt(value, "start");
		s.duration_ms = cJsonGetInt(value, "duration");
		s.end_ms = s.start_ms + s.duration_ms;
		s.text = cJsonGetStr(value, "text");
		recvSubtitleMessage(s);
	}
	else if (!strcmp(key, "s_a"))
	{
		/* gstplayer2 10037 with -G: a picture page as PNG files, "r":[] clears */
		subtitleMessage s;
		cJsonReadSubtitleCue(value, mGraphicSubDir, s);
		recvSubtitleMessage(s);
	}
	else if (!strcmp(key, "s_f"))
	{
		/* the player reset its subtitle output (seek, track switch) */
		recvSubtitleFlush();
	}
	else if (!strcmp(key, "PLAYBACK_LENGTH"))
	{
		if (!cJsonGetInt(value, "sts"))
		{
			recvLength(0, lengthToMs(cJsonGetDouble(value, "length")));
		}
	}
	else if (!strcmp(key, "J"))
	{
		int positionInMs = cJsonGetInt(value, "ms");
		recvPosition(0, positionInMs);
	}
	else if (!strcmp(key, "c_l"))
	{
		/* gstplayer2 ("c_l" in GSTPLAYER_EXTENDED): MKV / MP4 chapters, sent by itself */
		std::vector<chapterEntry> chapters;
		cJsonReadChapters(value, chapters);
		recvChapters(chapters);
	}
	else if (!strcmp(key, "m_t"))
	{
		/* the song of a stream without video (ICY StreamTitle, tags):
		 * {"m_t":{"rt":"Artist - Title","t":"Title","a":"Artist"}} */
		recvMetadata(cJsonGetStr(value, "t"), cJsonGetStr(value, "a"), cJsonGetStr(value, "rt"));
	}
	else if (!strcmp(key, "PLAYBACK_BUFFERING"))
	{
		recvBuffering(cJsonGetInt(value, "percent", -1));
	}
	else if (!strcmp(key, "BITRATE"))
	{
		/* measured by gstplayer2 in kbit/s, -1 unknown */
		recvBitrateKbps(cJsonGetInt(value, "v", -1), cJsonGetInt(value, "a", -1));
	}
	else if (!strcmp(key, "GST_ERROR"))
	{
		errorMessage e;
		e.message = cJsonGetStr(value, "msg");
		/* "fatal" 0 (gstplayer2): the playback goes on, e.g. the audio sink
		 * cannot play the codec while the picture runs - not an error that
		 * ends the stream. Older gstplayer versions do not send it. */
		if (!cJsonGetInt(value, "fatal", 1))
		{
			eWarning("GstPlayer::handleJsonOutput - GStreamer error, playback goes on: %s", maskSecrets(e.message).c_str());
			return;
		}
		e.code = gstErrorCode(cJsonGetStr(value, "domain"), cJsonGetInt(value, "code", -1), cJsonGetInt(value, "http", 0));
		/* the first error of a play is the cause; gstplayer2 before 10041
		 * sends follow-up errors after it ("Internal data stream error",
		 * http 0) which would hide an HTTP 403/404 from the reconnect rule */
		if (mErrorReported)
		{
			eWarning("GstPlayer::handleJsonOutput - GStreamer error after the error, ignored: %d: %s", e.code, maskSecrets(e.message).c_str());
			return;
		}
		eWarning("GstPlayer::handleJsonOutput - GStreamer error %d: %s", e.code, maskSecrets(e.message).c_str());
		mErrorReported = true;
		recvErrorMessage(e);
	}
	else if (!strcmp(key, "GST_MISSING_PLUGIN"))
	{
		errorMessage e;
		char buf[512];
		/* gstplayer2 names the media type ("caps": video/x-h265) */
		std::string name = cJsonGetStr(value, "caps");
		if (name.empty())
			name = cJsonGetStr(value, "msg");
		/* TRANSLATORS: %s is the name of the missing GStreamer plugin */
		snprintf(buf, sizeof(buf), SAPP_TR("GStreamer plugin %s is not available!"), name.c_str());
		e.message = buf;
		/* shown, but not the error the stream ends with: the plugin may be
		 * missing only for a track that is not played (a subtitle codec).
		 * If the stream cannot play, a fatal GST_ERROR follows. Before,
		 * a later clean end counted as an end with an error (live
		 * reconnect: lost connection) */
		e.fatal = false;
		recvErrorMessage(e);
	}
	else if (!strcmp(key, "GST_WARNING") || !strcmp(key, "PLAYBACK_REDIRECT"))
	{
		/* a problem gstplayer2 worked around (restart, pause), a followed redirect */
		eDebug("GstPlayer::handleJsonOutput - %s: %s", key, maskSecrets(cJsonGetStr(value, !strcmp(key, "GST_WARNING") ? "msg" : "uri")).c_str());
	}
	else if (!strcmp(key, "PLAYBACK_STOP"))
	{
		/* the reason of an end that was not "q": eos_fix (no progress for
		 * 10 s), stop_hang, abort, ctrl-c, opening; the end itself comes
		 * with the exit of the process */
		if (cJsonGetInt(value, "eos_fix"))
			eDebug("GstPlayer::handleJsonOutput - end without EOS at %d ms", cJsonGetInt(value, "ms"));
		else if (cJsonGetInt(value, "sts"))
			eDebug("GstPlayer::handleJsonOutput - stopped with sts %d", cJsonGetInt(value, "sts"));
	}
	else if (!strcmp(key, "PLAYBACK_CONTINUE"))
	{
		if (!cJsonGetInt(value, "sts"))
		{
			recvResumed(0);
			return;
		}
		recvResumed(1);
	}
	else if (!strcmp(key, "PLAYBACK_PAUSE"))
	{
		if (!cJsonGetInt(value, "sts"))
		{
			recvPaused(0);
			return;
		}
		recvPaused(1);
	}
	else if (!strcmp(key, "PLAYBACK_FASTFORWARD") || !strcmp(key, "PLAYBACK_FASTBACKWARD") || !strcmp(key, "PLAYBACK_SLOWMOTION"))
	{
	}
	else if (!strcmp(key, "PLAYBACK_TRICK_END"))
	{
		/* winding reached the start (dir < 0) or the end, as exteplayer3 */
		recvWindEnd(cJsonGetInt(value, "dir"));
	}
	else if (!strcmp(key, "PLAYBACK_SEEK_ABS"))
	{
		if (!cJsonGetInt(value, "sts"))
		{
			recvSeekTo(0, 0);
			return;
		}
		recvSeekTo(1, 0);
	}
	else if (!strcmp(key, "PLAYBACK_SEEK"))
	{
		if (!cJsonGetInt(value, "sts"))
		{
			recvSeekRelative(0, 0);
			return;
		}
		recvSeekRelative(1, 0);
	}
	else
	{
		eDebug("GstPlayer::handleJsonOutput - unhandled key \"%s\"", key);
	}
}
