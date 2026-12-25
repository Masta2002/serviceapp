#ifndef __serviceapp__common_
#define __serviceapp__common_

#ifndef NO_PYTHON
#include <Python.h>
#endif

#ifndef NO_UCHARDET
#include <uchardet/uchardet.h>
#endif

#include <algorithm>
#include <cctype>
#include <functional>
#include <locale>
#include <map>
#include <string>
#include <vector>
#include <sstream>
#include <libintl.h>

/* a text the user sees, translated with the catalogs of the plugin: the
 * Python part binds the text domain "ServiceApp" for the whole process.
 * updateallpo.sh takes these strings into ServiceApp.pot (-kSAPP_TR). */
#define SAPP_TR(text) dgettext("ServiceApp", text)

class SettingEntry;

typedef std::map<std::string, std::string> HeaderMap;
typedef std::map<std::string, SettingEntry> SettingMap;
typedef SettingMap::const_iterator SettingIter;

class IOption
{
public:
	virtual int update(const std::string&, const std::string&) = 0;
    virtual void print() const = 0;
};

class SettingEntry
{
public:
    SettingEntry();
    SettingEntry(const std::string &app_arg, int value, const std::string value_type);
    SettingEntry(const std::string &app_arg, const std::string &value, const std::string value_type);
    SettingEntry(const std::string &app_arg, const std::string value_type);
    void setValue(int value);
    void setValue(std::string value);
    std::string getAppArg() const;
    std::string getValue() const;
    int getValueInt() const;
    std::string toString() const;
    std::string getType() const;
    bool isSet() const;
private:
    bool m_is_set;
    std::string m_app_arg;
    std::string m_string_value;
    int m_int_value;
    std::string m_value_type;
};

class Url
{
    std::string m_url;
    std::string m_proto;
    std::string m_userinfo;
    std::string m_host;
    unsigned int m_port;
    std::string m_path;
    std::string m_query;
    std::string m_fragment;
    std::string url() const;
    std::string host() const;
    unsigned int port() const;
    std::string path() const;
    std::string query() const;
    std::string fragment() const;
    void parseUrl(const std::string url);

public:
    Url(const std::string &url);
    std::string url(){return m_url;}
    std::string proto(){return m_proto;}
    // "user:password" of user:password@host, still percent-encoded
    std::string userinfo(){return m_userinfo;}
    // an IPv6 literal without its brackets, as getaddrinfo() wants it
    std::string host(){return m_host;}
    int port(){return m_port;}
    std::string path(){return m_path;}
    std::string query(){return m_query;}
    std::string fragment(){return m_fragment;}
};

void splitExtension(const std::string &path, std::string &basename, std::string &extension);
void splitPath(const std::string &path, std::string &dirpath, std::string &filename);
// names in the order of the definition (and of the callers): files first
int listDir(const std::string &dirpath, std::vector<std::string> *files, std::vector<std::string> *directories);

#ifndef NO_UCHARDET
int detectEncoding(const std::string &content, std::string &encoding);
#endif

#ifndef NO_PYTHON
int convertToUTF8(const std::string &input_string, const std::string &input_encoding, std::string &output_string);
int convertToUTF8(const std::string &input_string, std::string &output_string);
#endif
HeaderMap getHeaders(const std::string& url);
/* a text for the log without its secrets, users post their logs: CENC keys,
 * tokens, passwords, cookies and the account in the path of an Xtream url
 * become "***", the names stay. Works on any text (also player output). */
std::string maskSecrets(const std::string &text);
/* argument i of a player command line for the log: maskSecrets() and the
 * keys that follow --key, -5, -6 and -7 */
std::string argForLog(const std::vector<std::string> &args, size_t i);
/* percent-decoding, false on a broken escape ('%' without two hex digits);
 * plusAsSpace for form encoding (the header fragment), not for URL parts
 * such as the user info */
bool urlUnquote(const std::string &in, std::string &out, bool plusAsSpace);
/* CENC keys of #sapp_key=kid:key[,kid:key...] (exteplayer3 and gstplayer2
 * --key): only the characters of hex, UUID and base64 forms */
bool isValidKeyList(const std::string &list);
/* one option pair per list entry: --key kid:key --key kid2:key2 */
void appendKeyListArgs(std::vector<std::string> &args, const std::string &option, const std::string &list);
/* graphic subtitles (-G of exteplayer3 and gstplayer2): the pictures of a
 * player go to a directory of its own below the base directory, the next
 * player (zap, live reconnect) may start before this one has ended. It is
 * emptied at the start and removed when the player has stopped; eServiceApp
 * deletes each file once its cue is over. */
void clearGraphicSubDir(const std::string &dir, bool remove);
/* creates and empties the directory of a player below base (only below
 * /tmp/, letters, digits and "/ . _ - +", no ".."); dir keeps its name
 * once set. false: the base directory is refused */
bool prepareGraphicSubDir(const std::string &base, std::string &dir);

inline void rtrim_i(std::string &s) {
    s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char ch) {
        return !std::isspace(ch);
    }).base(), s.end());
}

inline std::string& rtrim(std::string& s)
{
    rtrim_i(s);
    return s;
}
/*
inline std::string &rtrim(std::string &s)
{
    s.erase(std::find_if(s.rbegin(), s.rend(),
            std::not1(std::ptr_fun<int, int>(std::isspace))).base(), s.end());
    return s;
}
*/

#endif
