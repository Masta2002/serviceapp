#include <dirent.h>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <map>
#include <stdint.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "common.h"
#ifndef NO_PYTHON
#include <Python.h>
#endif

SettingEntry::SettingEntry():m_is_set(false), m_int_value(0){}
SettingEntry::SettingEntry(const std::string &app_arg, int value, const std::string value_type):
    m_is_set(true),
    m_app_arg(app_arg), m_int_value(value), m_value_type(value_type){}
SettingEntry::SettingEntry(const std::string &app_arg, const std::string &value, const std::string value_type):
    m_is_set(true),
    m_app_arg(app_arg), m_string_value(value), m_int_value(0), m_value_type(value_type){}
SettingEntry::SettingEntry(const std::string &app_arg, const std::string value_type):
    m_is_set(false),
    m_app_arg(app_arg), m_int_value(0), m_value_type(value_type){}

void SettingEntry::setValue(int value)
{
    m_is_set = true;
    m_int_value = value;
}

void SettingEntry::setValue(std::string value)
{
    if (value.empty())
        return;
    m_is_set = true;
    m_string_value = value;
}

std::string SettingEntry::getAppArg() const
{
    return m_app_arg;
}

std::string SettingEntry::getValue() const
{
    if (m_value_type == "int" || m_value_type == "bool" || m_value_type == "nonzero")
    {
        std::stringstream ss;
        ss << m_int_value;
        return ss.str();
    }
    return m_string_value;
}

int SettingEntry::getValueInt() const { return m_int_value; }

std::string SettingEntry::toString() const
{
    std::stringstream ss;
    if (!m_is_set)
    {
        ss << "not set";
    }
    else
    {
        ss << getValue();
    }
    return ss.str();
}

bool SettingEntry::isSet() const {return m_is_set;}
std::string SettingEntry::getType() const { return m_value_type; }

Url::Url(const std::string& url):
    m_url(url),
    m_port(-1)
{
    parseUrl(url);
}

void Url::parseUrl(std::string url)
{
    size_t delim_start = url.find("://");
    if (delim_start == std::string::npos)
        return;
    size_t fragment_start = url.find("#");
    if (fragment_start != std::string::npos)
    {
        m_fragment = url.substr(fragment_start + 1);
        m_url = url = url.substr(0, url.length() - m_fragment.length() - 1);
    }
    m_proto = url.substr(0, delim_start);

    // the authority ends at the path or, without a path, at the query:
    // "http://host?u=http://x" must not take "host?u=http:" as host
    size_t authority_start = delim_start + 3;
    size_t path_start = url.find_first_of("/?", authority_start);
    std::string authority, path;
    if (path_start != std::string::npos)
    {
        authority = url.substr(authority_start, path_start - authority_start);
        path = url.substr(path_start);
    }
    else
    {
        authority = url.substr(authority_start);
    }
    // user:password@host - the host is what follows the last '@'
    size_t userinfo_end = authority.rfind('@');
    if (userinfo_end != std::string::npos)
    {
        m_userinfo = authority.substr(0, userinfo_end);
        authority = authority.substr(userinfo_end + 1);
    }
    std::string host = authority, port;
    if (!host.empty() && host[0] == '[')
    {
        // IPv6 literal "[2001:db8::1]:8080": its colons are not the port
        size_t literal_end = host.find(']');
        if (literal_end != std::string::npos)
        {
            if (host.compare(literal_end + 1, 1, ":") == 0)
                port = host.substr(literal_end + 2);
            host = host.substr(1, literal_end - 1);
        }
    }
    else
    {
        size_t port_start = host.find(':');
        if (port_start != std::string::npos)
        {
            port = host.substr(port_start + 1);
            host = host.substr(0, port_start);
        }
    }
    // "host:" or a port with garbage keeps the default port of the scheme
    if (!port.empty() && port.size() <= 5 && port.find_first_not_of("0123456789") == std::string::npos)
        m_port = atoi(port.c_str());
    // no path is the root path: the HTTP request line needs one
    if (path.empty() || path[0] == '?')
        path = "/" + path;
    size_t query_start = path.find("?");
    if (query_start != std::string::npos)
    {
        m_query = path.substr(query_start+1);
        path = path.substr(0, query_start);
    }
    m_host = host;
    m_path = path;
}

void splitExtension(const std::string &path, std::string &basename, std::string &extension)
{
    size_t filename_idx = path.find_last_of('/');
    size_t extension_idx = path.find_last_of('.');
    bool has_extension = (extension_idx != std::string::npos
            && (filename_idx == std::string::npos || extension_idx > filename_idx));
    if (has_extension)
    {
        basename = path.substr(0, extension_idx);
        extension = path.substr(extension_idx);
    }
    else
    {
        basename = path;
        extension = "";
    }
}

void splitPath(const std::string &path, std::string &dirpath, std::string &filename)
{
    size_t filename_idx = path.find_last_of('/');
    if (filename_idx != std::string::npos)
    {
        dirpath = path.substr(0, filename_idx);
        filename = path.substr(filename_idx + 1);
    }
    else
    {
        dirpath = "";
        filename = path;
    }
}

int listDir(const std::string &dirpath, std::vector<std::string> *files, std::vector<std::string> *directories)
{
    DIR *dp;
    if ((dp = opendir(dirpath.c_str())) == NULL)
    {
        fprintf(stderr, "listDir(%s) - error in opendir: %m\n",
                dirpath.c_str());
        return -1;
    }

    std::string filepath;
    struct dirent *entry;
    struct stat statbuf;
    while ((entry = readdir(dp)) != NULL)
    {
        if (!strcmp("..", entry->d_name) || !strcmp(".", entry->d_name))
        {
            continue;
        }
        bool isDir;
#ifdef _DIRENT_HAVE_D_TYPE
        // the type from readdir() itself: a movie directory with thousands
        // of files needs no stat() per entry. Only an unknown type (some
        // file systems) and symlinks (the target decides) are looked up.
        if (entry->d_type != DT_UNKNOWN && entry->d_type != DT_LNK)
        {
            isDir = entry->d_type == DT_DIR;
        }
        else
#endif
        {
            if (*dirpath.rbegin() == '/')
                filepath = dirpath + entry->d_name;
            else
                filepath = dirpath + "/" + entry->d_name;
            // a failed stat (broken symlink, entry removed meanwhile) leaves
            // statbuf undefined: skip the entry instead of guessing its type
            if (stat(filepath.c_str(), &statbuf) != 0)
            {
                continue;
            }
            isDir = S_ISDIR(statbuf.st_mode);
        }
        if (isDir)
        {
            if (directories != NULL)
            {
                directories->push_back(entry->d_name);
            }
        }
        else
        {
            if (files != NULL)
            {
                files->push_back(entry->d_name);
            }
        }
    }
    if (closedir(dp) == -1)
    {
        fprintf(stderr, "listDir(%s) - error in closedir: %m\n", dirpath.c_str());
    }
    return 0;
}

static const uint8_t iso8859_2_unused_utf8[10][2] = {
    {0xc2,0x8a},{0xc2,0x8c},{0xc2,0x8d},{0xc2,0x8e},{0xc2,0x8f},
    {0xc2,0x9a},{0xc2,0x9c},{0xc2,0x9d},{0xc2,0x9e},{0xc2,0x9f}};


#ifndef NO_UCHARDET
/* the start of a text is enough to tell its encoding; feeding uchardet the
 * whole file (on the main thread) only costs time */
#define DETECT_ENCODING_MAX_BYTES (64 * 1024)

int detectEncoding(const std::string &content, std::string &encoding)
{
    uchardet_t handle = uchardet_new();
    size_t length = std::min(content.length(), (size_t) DETECT_ENCODING_MAX_BYTES);
    int retval = uchardet_handle_data(handle, content.c_str(), length);
    if (retval != 0)
    {
        fprintf(stderr, "uchardet error: handle data error.\n");
        uchardet_delete(handle);
        return 1;
    }
    uchardet_data_end(handle);
    encoding = (uchardet_get_charset(handle));
    uchardet_delete(handle);
    return 0;
}
#endif

#ifndef NO_PYTHON
int convertToUTF8(const std::string &input_string, const std::string &input_encoding, std::string &output_string)
{
    // decode the raw bytes from input_encoding to str, then take its utf-8 form
    PyObject *py_unicode = PyUnicode_Decode(input_string.data(), input_string.length(), input_encoding.c_str(), "strict");
    if (py_unicode == NULL)
    {
        PyErr_Print();
        return 1;
    }
    Py_ssize_t size = 0;
    const char *utf8 = PyUnicode_AsUTF8AndSize(py_unicode, &size);
    if (utf8 == NULL)
    {
        Py_DECREF(py_unicode);
        PyErr_Print();
        return 1;
    }
    // utf8 belongs to py_unicode, copy it before the release
    output_string.assign(utf8, size);
    Py_DECREF(py_unicode);
    return 0;
}

int convertToUTF8(const std::string &input_string, std::string &output_string)
{
    std::string input_encoding;
    if (detectEncoding(input_string, input_encoding) != 0)
    {
        fprintf(stderr, "convertToUTF8 - cannot detect encoding\n");
        return -1;
    }
    fprintf(stderr, "convertToUTF8 - detected input encoding: %s\n", input_encoding.c_str());
    if (convertToUTF8(input_string, input_encoding, output_string) != 0)
    {
        fprintf(stderr, "convertToUTF8 - cannot convert to utf-8");
        return -1;
    }
    // workaround when uchardet detects wrongly ISO-8859-2 instead
    // of WINDOWS-1250
    if (input_encoding == "ISO-8859-2")
    {
        bool decode_again = false;
        for (int i = 0; i < 10; i++)
        {
            fprintf(stderr, "convertToUTF8 - looking for %#x,%#x: ", iso8859_2_unused_utf8[i][0], iso8859_2_unused_utf8[i][1]);
            void *ptr = memmem(output_string.c_str(), output_string.length(), iso8859_2_unused_utf8[i], 2);
            if (ptr != NULL)
            {
                fprintf(stderr, "found\n");
                decode_again = true;
                break;
            }
            printf("not found\n");
        }
        if (decode_again)
        {
            fprintf(stderr, "convertToUTF8 - ISO-8859-2 is not right encoding, trying WINDOWS-1250\n");
            if (0 != convertToUTF8(input_string, "WINDOWS-1250", output_string))
            {
                fprintf(stderr, "convertToUTF8 - cannot convert to utf-8");
                return -1;
            }
        }
    }
    return 0;
}
#endif

static int hexValue(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

bool urlUnquote(const std::string &in, std::string &out, bool plusAsSpace)
{
    // std::string, not a C string: a decoded %00 must stay visible to the
    // caller, which rejects it, instead of silently cutting the value
    std::string result;
    result.reserve(in.size());
    for (size_t i = 0; i < in.size(); i++)
    {
        char c = in[i];
        if (c == '+' && plusAsSpace)
            c = ' ';
        else if (c == '%')
        {
            int high = i + 1 < in.size() ? hexValue(in[i + 1]) : -1;
            int low = i + 2 < in.size() ? hexValue(in[i + 2]) : -1;
            if (high < 0 || low < 0)
                return false;
            c = (char)((high << 4) | low);
            i += 2;
        }
        result += c;
    }
    out = result;
    return true;
}

/* ---- masking of the log lines ---- */

static std::string lowerAscii(const std::string &in)
{
    std::string out(in);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return out;
}

static bool endsWithAny(const std::string &text, const std::vector<std::string> &ends)
{
    return std::any_of(ends.begin(), ends.end(), [&text](const std::string &end) {
        return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
    });
}

// a header with credentials (lower case): its value goes up to the end of the line
static bool isSecretHeader(const std::string &name)
{
    static const std::vector<std::string> headers = {"cookie", "authorization"};
    static const std::vector<std::string> ends = {"-token", "-key"};
    // #EXT-X-KEY: of a playlist names the key file, not the key
    const bool option = name[0] == '-' || name.compare(0, 6, "ext-x-") == 0;
    return endsWithAny(name, headers) || (!option && endsWithAny(name, ends));
}

// a parameter name (lower case) that is a secret; the short, common names only
// in a query or in the header fragment of a url
static bool isSecretParam(const std::string &name, bool inUrl)
{
    static const std::vector<std::string> ends = {"token", "password", "passwd", "pwd", "secret", "signature",
        "apikey", "api_key", "api-key", "_key", "cookie", "authorization", "sessionid"};
    static const std::vector<std::string> urlNames = {"user", "username", "pass", "key", "auth", "sig", "hmac",
        "mac", "sn", "device_id", "client_id", "hdnts", "hdnea", "hdntl"};
    return endsWithAny(name, ends)
        || (inUrl && std::find(urlNames.begin(), urlNames.end(), name) != urlNames.end());
}

// "1234", "1234.ts"; any: every extension, else only those of a live stream
static bool isStreamId(const std::string &segment, bool any)
{
    size_t digits = segment.find_first_not_of("0123456789");
    if (digits == 0 || segment.empty())
        return false;
    if (digits == std::string::npos)
        return true;
    std::string ext = segment.substr(digits);
    return any ? ext[0] == '.' : ext == ".ts" || ext == ".m3u8";
}

/* the account in the path of an Xtream url: /live/<user>/<password>/1.ts,
 * /timeshift/<user>/<password>/<min>/<start>/1.ts, /play/<token>/ts and, only
 * where the text is known to be a url, the short form /<user>/<password>/1 */
static std::string maskUrlPath(const std::string &path, bool isUrl)
{
    std::vector<std::string> segments;
    size_t start = 1;
    while (start <= path.size())
    {
        size_t end = std::min(path.find('/', start), path.size());
        segments.push_back(path.substr(start, end - start));
        start = end + 1;
    }
    const size_t count = segments.size();
    if (count < 2)
        return path;
    const std::string kind = lowerAscii(segments[0]);
    const std::string &last = segments[count - 1];
    size_t first = 0;
    size_t masked = 0;
    if ((count == 4 && (kind == "live" || kind == "movie" || kind == "series") && isStreamId(last, true))
            || (count == 6 && kind == "timeshift" && isStreamId(last, true)))
    {
        first = 1;
        masked = 2;
    }
    else if (kind == "play" && segments[1].size() >= 16)
    {
        first = 1;
        masked = 1;
    }
    else if (isUrl && count == 3 && isStreamId(last, false))
        masked = 2;
    std::string out;
    for (size_t i = 0; i < count; i++)
        out += "/" + (i >= first && i < first + masked ? std::string("***") : segments[i]);
    return out;
}

// user:password@ and the paths of the urls and of the request line
static std::string maskUrls(const std::string &text)
{
    static const char *const pathEnd = "?#& \t\r\n\"'<>|\\";
    std::string out;
    out.reserve(text.size());
    size_t pos = 0;
    while (pos < text.size())
    {
        const bool lineStart = pos == 0 || text[pos - 1] == '\n';
        if (lineStart && text.compare(pos, 5, "GET /") == 0)
        {
            size_t end = std::min(text.find_first_of(pathEnd, pos + 4), text.size());
            out += "GET " + maskUrlPath(text.substr(pos + 4, end - pos - 4), true);
            pos = end;
        }
        else if (lineStart && text[pos] == '/')
        {
            // a relative url of a playlist, but also the path of a local file
            size_t end = std::min(text.find_first_of(pathEnd, pos), text.size());
            out += maskUrlPath(text.substr(pos, end - pos), false);
            pos = end;
        }
        else if (text.compare(pos, 3, "://") == 0)
        {
            out += "://";
            pos += 3;
            size_t end = std::min(text.find_first_of("/?# \t\r\n\"'<>|\\", pos), text.size());
            // resolve://http://... : the next round takes the inner url
            if (text.compare(end, 2, "//") == 0)
                continue;
            size_t at = text.rfind('@', end);
            if (at != std::string::npos && at >= pos && at < end)
            {
                out += "***";
                pos = at;
            }
            out += text.substr(pos, end - pos);
            pos = end;
            if (pos < text.size() && text[pos] == '/')
            {
                end = std::min(text.find_first_of(pathEnd, pos), text.size());
                out += maskUrlPath(text.substr(pos, end - pos), true);
                pos = end;
            }
        }
        else
            out += text[pos++];
    }
    return out;
}

// the character of a "%xx" at pos, 0 without one
static char escapedChar(const std::string &text, size_t pos)
{
    if (pos + 2 >= text.size() || text[pos] != '%')
        return 0;
    int high = hexValue(text[pos + 1]);
    int low = hexValue(text[pos + 2]);
    return high < 0 || low < 0 ? 0 : (char)((high << 4) | low);
}

// the end of a parameter value that starts at pos; escaped: the "=" was a "%3D"
static size_t paramValueEnd(const std::string &text, size_t pos, const std::string &name, bool escaped)
{
    const bool header = isSecretHeader(name);
    const bool list = header || endsWithAny(name, {"_key"}); // kid:key,kid:key
    const std::string stops = header ? "&\r\n\"" : list ? "&#| \t\r\n\"'<>\\" : "&#|,; \t\r\n\"'<>()\\";
    for (; pos < text.size(); pos++)
    {
        if (stops.find(text[pos]) != std::string::npos)
            break;
        const char c = escaped ? escapedChar(text, pos) : 0;
        if (c == '&' || c == '#' || c == '|')
            break;
    }
    return pos;
}

// name=value, name%3Dvalue and "Header: value"
static std::string maskParams(const std::string &text)
{
    std::string out;
    out.reserve(text.size());
    char before = '\n';
    size_t pos = 0;
    while (pos < text.size())
    {
        size_t end = pos;
        while (end < text.size() && (std::isalnum((unsigned char)text[end]) || text[end] == '_' || text[end] == '-'))
            end++;
        if (end == pos)
        {
            const char c = escapedChar(text, pos);
            before = c ? c : text[pos];
            out.append(text, pos, c ? 3 : 1);
            pos += c ? 3 : 1;
            continue;
        }
        const std::string name = lowerAscii(text.substr(pos, end - pos));
        const bool inUrl = before == '?' || before == '&' || before == '#' || before == ';';
        before = text[end - 1];
        out.append(text, pos, end - pos);
        pos = end;
        const bool escaped = escapedChar(text, pos) == '=';
        if (escaped || (pos < text.size() && text[pos] == '='))
        {
            if (!isSecretParam(name, inUrl))
                continue;
            size_t value = pos + (escaped ? 3 : 1);
            end = paramValueEnd(text, value, name, escaped);
            out.append(text, pos, value - pos);
            if (end > value)
                out += "***";
            pos = end;
            before = '=';
        }
        else if (pos < text.size() && text[pos] == ':' && isSecretHeader(name))
        {
            size_t value = std::min(text.find_first_not_of(" \t", pos + 1), text.size());
            end = std::min(text.find_first_of("\r\n", value), text.size());
            out.append(text, pos, value - pos);
            if (end > value)
                out += "***";
            pos = end;
        }
    }
    return out;
}

std::string maskSecrets(const std::string &text)
{
    return maskParams(maskUrls(text));
}

std::string argForLog(const std::vector<std::string> &args, size_t i)
{
    const std::string &arg = args[i];
    if (i > 0)
    {
        const std::string &option = args[i - 1];
        if (option == "--key")
        {
            // kid:key, the key id tells which one was given
            size_t colon = arg.find(':');
            return colon == std::string::npos ? "***" : arg.substr(0, colon + 1) + "***";
        }
        // the CENC keys of exteplayer3 for all, the video and the audio tracks
        if (option == "-5" || option == "-6" || option == "-7")
            return "***";
    }
    return maskSecrets(arg);
}

// a name or value of the fragment as the user wrote it; a stray '%' (no
// escape) keeps that one text as it is instead of failing all headers
static std::string headerUnquote(const std::string &in)
{
    std::string out;
    if (urlUnquote(in, out, true))
        return out;
    // not the text itself: it may be a cookie or a token
    fprintf(stderr, "getHeaders - cannot unquote a text of %zu characters, taking it as it is\n", in.size());
    return in;
}

HeaderMap getHeaders(const std::string& url)
{
    std::map<std::string, std::string> headers;
    size_t pos = url.find('#');
    if (pos != std::string::npos && (url.compare(0, 4, "http") == 0 || url.compare(0, 4, "rtsp") == 0))
    {
        std::string headers_str = url.substr(pos + 1);
        // split first, decode each name and value on its own: decoding the
        // whole fragment first turned an encoded "%26" or "%3D" inside a
        // value into a separator
        size_t start = 0;
        while (start <= headers_str.size())
        {
            size_t end = headers_str.find('&', start);
            std::string pair = headers_str.substr(start, end == std::string::npos ? std::string::npos : end - start);
            start = end == std::string::npos ? headers_str.size() + 1 : end + 1;
            size_t eq = pair.find('=');
            if (eq == std::string::npos)
                continue;
            std::string name = headerUnquote(pair.substr(0, eq));
            std::string value = headerUnquote(pair.substr(eq + 1));
            // CR/LF would start a header of its own in the HTTP request of
            // the HLS explorer and in the player's header argument, NUL cuts
            // it: such a header is dropped, not repaired
            static const std::string forbidden("\r\n\0", 3);
            if (name.find_first_of(forbidden) != std::string::npos
                    || value.find_first_of(forbidden) != std::string::npos)
            {
                fprintf(stderr, "getHeaders - dropping header with CR/LF/NUL: '%s'\n", maskSecrets(pair).c_str());
                continue;
            }
            if (!name.empty() && !value.empty())
            {
                headers[name] = value;
            }
        }
    }
    return headers;
}


bool isValidKeyList(const std::string &list)
{
    /* kid:key pairs separated by "," or ";": hex digits, dashes (UUID form)
     * and base64 characters, nothing else goes to the player */
    if (list.empty())
        return false;
    for (size_t i = 0; i < list.size(); i++)
    {
        unsigned char c = (unsigned char)list[i];
        if (!(isalnum(c) || c == ':' || c == ',' || c == ';' || c == '-' || c == '_' || c == '+' || c == '/' || c == '='))
            return false;
    }
    return true;
}

void appendKeyListArgs(std::vector<std::string> &args, const std::string &option, const std::string &list)
{
    size_t start = 0;
    while (start <= list.size())
    {
        size_t end = list.find_first_of(",;", start);
        if (end == std::string::npos)
            end = list.size();
        if (end > start)
        {
            args.push_back(option);
            args.push_back(list.substr(start, end - start));
        }
        start = end + 1;
    }
}

void clearGraphicSubDir(const std::string &dir, bool remove)
{
    DIR *d = opendir(dir.c_str());
    if (d)
    {
        struct dirent *e;
        while ((e = readdir(d)) != NULL)
        {
            std::string n(e->d_name);
            if (n == "." || n == "..")
                continue;
            unlink((dir + "/" + n).c_str()); /* the .png pages and their .tmp while written */
        }
        closedir(d);
    }
    if (remove)
        rmdir(dir.c_str());
}

bool prepareGraphicSubDir(const std::string &base, std::string &dir)
{
    /* only below /tmp (RAM), the directory is emptied; the characters
     * gstplayer2 takes for -G (exteplayer3 takes any) */
    bool ok = base.compare(0, 5, "/tmp/") == 0 && base.find("..") == std::string::npos;
    for (size_t i = 0; ok && i < base.size(); i++)
    {
        unsigned char c = (unsigned char)base[i];
        ok = isalnum(c) || c == '/' || c == '.' || c == '_' || c == '-' || c == '+';
    }
    if (!ok)
        return false;
    if (dir.empty())
    {
        /* one counter for every player: an exteplayer3 and a gstplayer2
         * that run at the same time (zap) never share a directory */
        static unsigned int instance = 0;
        dir = base + "/" + std::to_string(++instance);
    }
    mkdir(base.c_str(), 0755);
    mkdir(dir.c_str(), 0755);
    clearGraphicSubDir(dir, false);
    return true;
}
