// Checks what the log lines hide and what they keep: make -C test log_mask && test/log_mask
#include <cstdio>
#include <string>
#include <vector>

#include "common.h"

static int failed = 0;

static void check(const std::string &got, const std::string &want)
{
    if (got == want)
        return;
    failed++;
    printf("FAILED\n  got:  %s\n  want: %s\n", got.c_str(), want.c_str());
}

static void mask(const std::string &text, const std::string &want)
{
    check(maskSecrets(text), want);
}

static void keep(const std::string &text)
{
    check(maskSecrets(text), text);
}

int main()
{
    // keys and tokens of the url and of its header fragment
    mask("http://h/a.mpd#sapp_key=00ff:11ee,22:33&User-Agent=Me", "http://h/a.mpd#sapp_key=***&User-Agent=Me");
    mask("http://h/a.mpd&cenc_decryption_key=0011", "http://h/a.mpd&cenc_decryption_key=***");
    mask("cenc_decryption_key=0011", "cenc_decryption_key=***");
    mask("https://h/i.m3u8?id=5&token=abc.def-1&q=hd", "https://h/i.m3u8?id=5&token=***&q=hd");
    mask("https://h/i.m3u8?Access_Token=abc", "https://h/i.m3u8?Access_Token=***");
    mask("https://h/i.m3u8?hdnts=exp=1~acl=/*~hmac=ab", "https://h/i.m3u8?hdnts=***");
    mask("http://h/get.php?username=me&password=pw&type=m3u", "http://h/get.php?username=***&password=***&type=m3u");
    mask("http://h/p?u=http%3A%2F%2Fx%3Ftoken%3Dabc%26a%3D1", "http://h/p?u=http%3A%2F%2Fx%3Ftoken%3D***%26a%3D1");
    mask("http://h/a#Cookie=a=1; b=2&Referer=http://r/", "http://h/a#Cookie=***&Referer=http://r/");
    mask("http://h/a#Authorization=Bearer abc", "http://h/a#Authorization=***");

    // the account in the url
    mask("http://me:pw@h:8080/a.ts", "http://***@h:8080/a.ts");
    mask("http://me:p@w@h/a.ts", "http://***@h/a.ts");
    mask("http://h:80/live/me/pw/12.m3u8?a=1", "http://h:80/live/***/***/12.m3u8?a=1");
    mask("http://h/movie/me/pw/12.mkv", "http://h/movie/***/***/12.mkv");
    mask("http://h/timeshift/me/pw/60/2026-12-25:10-00/12.ts", "http://h/timeshift/***/***/60/2026-12-25:10-00/12.ts");
    mask("http://h:8080/me/pw/12", "http://h:8080/***/***/12");
    mask("http://h/play/abcdefghijklmnopqrst/ts", "http://h/play/***/ts");
    mask("resolve://http://h/live/me/pw/12.ts", "resolve://http://h/live/***/***/12.ts");
    mask("Opening 'http://h/live/me/pw/12.ts' for reading", "Opening 'http://h/live/***/***/12.ts' for reading");
    mask("{\"msg\":\"404 http://h/me/pw/12.ts\"}", "{\"msg\":\"404 http://h/***/***/12.ts\"}");
    mask("/live/me/pw/12.m3u8", "/live/***/***/12.m3u8");

    // request and header lines
    mask("GET /me/pw/12.m3u8 HTTP/1.0\r\nHost: h\r\nAuthorization: Basic abc\r\nAccept: */*\r\n",
         "GET /***/***/12.m3u8 HTTP/1.0\r\nHost: h\r\nAuthorization: ***\r\nAccept: */*\r\n");
    mask("Set-Cookie: a=1; Path=/", "Set-Cookie: ***");
    mask("Cookie:a=1\r\nX-Auth-Token:abc\r\nReferer:http://r/\r\n", "Cookie:***\r\nX-Auth-Token:***\r\nReferer:http://r/\r\n");

    // the rest stays readable
    keep("");
    keep("http://h/a/b.m3u8?quality=hd#User-Agent=Mozilla/5.0 (X11)");
    keep("https://cdn/live/channel/720p/index.m3u8");
    keep("https://cdn/films/2026/12.mp4");
    keep("/media/hdd/12.ts");
    keep("/media/hdd/movie/a film (2026).mkv");
    keep("{\"PLAYBACK_LENGTH\":{\"length\":5400.5,\"sts\":0}}");
    keep("{\"a_c\":{\"id\":0,\"e\":\"A_AC3\",\"n\":\"ger\",\"c\":6}}");
    keep("keyframe at 12 key=1 user=2 100% done %zz");
    keep("#EXT-X-KEY:METHOD=AES-128,URI=\"https://h/k.bin\"");
    keep("reconnect_delay_max=15");
    keep("http://");
    keep("GET /");

    // the command line
    const std::vector<std::string> args = {"exteplayer3", "http://h/a.mpd", "--key", "00ff:11ee", "--key", "11ee",
        "-5", "0011", "-u", "Me"};
    const std::vector<std::string> want = {"exteplayer3", "http://h/a.mpd", "--key", "00ff:***", "--key", "***",
        "-5", "***", "-u", "Me"};
    for (size_t i = 0; i < args.size(); i++)
        check(argForLog(args, i), want[i]);

    printf(failed ? "%d checks failed\n" : "log mask ok\n", failed);
    return failed ? 1 : 0;
}
