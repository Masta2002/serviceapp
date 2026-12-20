#!/usr/bin/python
# -*- coding: utf-8 -*-
from os import remove
from os.path import isfile

from enigma import eEnv

from . import serviceapp


ID_SERVICEMP3 = 4097
ID_SERVICEGSTPLAYER = 5001
ID_SERVICEEXTEPLAYER3 = 5002

OPTIONS_SERVICEMP3_GSTPLAYER = 0
OPTIONS_SERVICEMP3_EXTEPLAYER3 = 0
OPTIONS_SERVICEMP3 = 0
OPTIONS_SERVICEGSTPLAYER = 1
OPTIONS_SERVICEEXTEPLAYER3 = 2
OPTIONS_USER = 3

_SERVICEMP3_REPLACE_PATH = eEnv.resolve("$sysconfdir/enigma2/serviceapp_replaceservicemp3")


def isExtEplayer3Available():
	return isfile(eEnv.resolve("$bindir/exteplayer3"))


def isGstPlayerAvailable():
	return isfile(eEnv.resolve("$bindir/gstplayer2"))


def isServiceMP3Replaced():
	return isfile(_SERVICEMP3_REPLACE_PATH)


def setServiceMP3Replace(replace):
	if replace:
		open(_SERVICEMP3_REPLACE_PATH, "wb").close()
	else:
		if isfile(_SERVICEMP3_REPLACE_PATH):
			remove(_SERVICEMP3_REPLACE_PATH)


def setServiceMP3GstPlayer():
	serviceapp.servicemp3_gstplayer_enable()


def setServiceMP3ExtEplayer3():
	serviceapp.servicemp3_exteplayer3_enable()


def setUseUserSettings():
	serviceapp.use_user_settings()


def canRecord():
	return bool(serviceapp.can_record())


def getVersion():
	# version of serviceapp (AC_INIT of configure.ac); an older library has none
	try:
		return serviceapp.version()
	except AttributeError:
		return None


AUTOTURNON_SUBTITLES_OFF = 0
AUTOTURNON_SUBTITLES_ALL = 1
AUTOTURNON_SUBTITLES_FORCED = 2


def setServiceAppSettings(settingId, HLSExplorer, autoSelectStream, connectionSpeedInKb, autoTurnOnSubtitles=True):
	# autoTurnOnSubtitles: False/True as before or AUTOTURNON_SUBTITLES_*
	return serviceapp.serviceapp_set_setting(
		settingId,
		HLSExplorer,
		autoSelectStream,
		connectionSpeedInKb,
		int(autoTurnOnSubtitles)
	)


def setGstreamerPlayerSettings(settingId, videoSink, audioSink, subtitleEnabled, bufferSize, bufferDuration, version=0, drmKey=False, canPlaybin3=False, usePlaybin3=False, graphicSubDir=None, logFile=None, logLevel=0):
	# version, drmKey, canPlaybin3: GSTPLAYER_EXTENDED of the installed gstplayer2 ("version",
	# "drmkey", "playbin3"); an option goes only to a player that reports it
	# usePlaybin3: play with playbin3 (only with canPlaybin3)
	# graphicSubDir: picture subtitles (PGS, DVB, VobSub) as PNG files below it ("gsub", 10037), None: off
	# logFile, logLevel: "Player log", gstplayer2 --log <file> -L <GStreamer debug level> (10029), None/0: off
	return serviceapp.gstplayer_set_setting(
		settingId,
		videoSink,
		audioSink,
		subtitleEnabled,
		bufferSize,
		bufferDuration,
		int(version or 0),
		bool(drmKey),
		bool(canPlaybin3),
		bool(usePlaybin3),
		graphicSubDir or None,
		logFile or None,
		int(logLevel or 0)
	)


def setExtEplayer3Settings(settingId, aacSwDecoding, dtsSwDecoding, wmaSwDecoding, lpcmInjection, downmix, ac3SwDecoding=False, eac3SwDecoding=False, mp3SwDecoding=False, rtmpProtocol=0, dtsAc3=False, truehdAc3=False, heaacAacLc=False, dtsEac3=False, truehdEac3=False, hlsQuality=0, hlsDefaultAudio=0, coverPath=None, graphicSubDir=None, logFile=None, logLevel=0):
	# dtsAc3 .. truehdEac3: exteplayer3 187 ("xcode" in EPLAYER3_EXTENDED), hlsQuality/hlsDefaultAudio: 185
	# coverPath: file for the embedded cover ("cover" in EPLAYER3_EXTENDED), None: off
	# graphicSubDir: graphic subtitles (PGS, DVB, XSUB) as PNG files below it (-G, exteplayer3 63), None: off
	# logFile: "Player log", ServiceApp writes the player output there, None: off; logLevel: its -L
	# levels (exteplayer3 178), 0 none, 1 warnings, 2 verbose
	return serviceapp.exteplayer3_set_setting(
		settingId,
		aacSwDecoding,
		dtsSwDecoding,
		wmaSwDecoding,
		lpcmInjection,
		downmix,
		ac3SwDecoding,
		eac3SwDecoding,
		mp3SwDecoding,
		rtmpProtocol,
		bool(dtsAc3),
		bool(truehdAc3),
		bool(heaacAacLc),
		bool(dtsEac3),
		bool(truehdEac3),
		int(hlsQuality),
		int(hlsDefaultAudio),
		coverPath or None,
		graphicSubDir or None,
		logFile or None,
		int(logLevel or 0)
	)
