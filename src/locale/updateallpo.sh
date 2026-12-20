#!/bin/bash
# Script to generate po files outside of the normal build process
#
# Pre-requisite:
# The following tools must be installed on your system and accessible from path
# find, xgettext, sed (gsed on macOS), msgcat, msguniq, msgmerge, msgattrib, msgfmt, msginit
#
# Run this script from within the locale folder.
#
# Author: Pr2 for OpenPLi Team
# Version: 1.0
#          1.1 - GNU find on Linux (-s -X only on macOS); check for the gettext
#                tools up front; drop the xml2po.py step (no such file, no xml
#                with strings); charset UTF-8 in the final pot; msginit with
#                the language, not the file name; skip the po rewrite when
#                only the POT-Creation-Date header changed (no empty git diffs)
#          1.2 - msgmerge --no-fuzzy-matching: no guessed (fuzzy) translations
#          1.3 - only the pot rewrite is skipped on a pure POT-Creation-Date
#                change, new languages and out-of-sync po files are still done
#          1.4 - a failed xgettext / msgcat / msguniq (or a pot without strings)
#                restores the previous pot and stops before the po files are
#                touched (an empty pot drops every translation); exit 1 when
#                msgfmt -c fails for a po; shell hygiene (quoting, "--", find
#                options as array); LANGS read with sed (no gawk)
#          1.5 - xgettext reads a file list (one run, its exit status counts;
#                "find -exec ... +" may split a long list into several runs,
#                each overwriting the output); a failed msgmerge counts as
#                failure and skips that po; a failed first run leaves no
#                partial pot; xgettext older than 0.23 does not read _() inside
#                f-strings (the strings would vanish and msgmerge drop their
#                translations): with such f-strings in the code the script
#                stops on an old xgettext (Ubuntu 24.04 has 0.21)
#
# The languages are the LANGS of Makefile.am: a new language needs its entry
# there, or it is neither updated nor installed.
#
localgsed="sed"
findoptions=()

if [[ "$OSTYPE" == "darwin"* ]]; then
	# Mac OSX
	printf "Script running on Mac OSX [%s]\n" "$OSTYPE"
	findoptions=(-s -X)
	localgsed="gsed"
fi

# fail early with a clear message instead of a cryptic "command not found"
for tool in "$localgsed" xgettext msgcat msguniq msgmerge msgattrib msgfmt msginit; do
	if ! command -v "$tool" > /dev/null 2>&1; then
		printf "Error: '%s' not found in PATH - install the gettext tools first.\n" "$tool" >&2
		exit 1
	fi
done

# xgettext reads _() inside f-strings from 0.23 on; an older one silently loses those strings
xgettext_version=$(xgettext --version | head -n 1 | "$localgsed" -E 's/.* ([0-9]+(\.[0-9]+)+).*/\1/')
if [[ "$(printf '%s\n' 0.23 "$xgettext_version" | sort -V | head -n 1)" != "0.23" ]]; then
	fstrings=$(grep -rIlE --include="*.py" "\bf(\"|')[^\"']*\{[^}]*\b_(ngettext)?\(" .. | head -n 5)
	if [[ -n "$fstrings" ]]; then
		printf "Error: xgettext %s does not read _() inside f-strings (needs 0.23 or newer), used in:\n%s\n" "$xgettext_version" "$fstrings" >&2
		exit 1
	fi
	printf "Note: xgettext %s is older than 0.23 (no f-strings with _() found, so it is fine here).\n" "$xgettext_version"
fi

PluginName=ServiceApp
printf "Po files update/creation from script starting.\n"
read -ra languages <<< "$("$localgsed" -n 's/^LANGS[[:space:]]*=[[:space:]]*//p' Makefile.am)"
if [[ ${#languages[@]} -eq 0 ]]; then
	printf "Error: no LANGS in Makefile.am.\n" >&2
	exit 1
fi

#
# Arguments to generate the pot and po files are not retrieved from the Makefile.
# So if parameters are changed in Makefile please report the same changes in this script
# (and in .github/scripts/check-translations.sh).
#

# keep the current pot around so we can tell a real string change from a
# pure POT-Creation-Date bump once the new one is built
if [[ -f "$PluginName.pot" ]]; then
	cp -- "$PluginName.pot" "$PluginName.pot.bak"
fi

rm -f -- "$PluginName-py.pot" "$PluginName-cpp.pot" "$PluginName-all.pot" "$PluginName-py.files" "$PluginName-cpp.files"
potok=""
printf "Creating temporary file %s-py.pot\n" "$PluginName"
find "${findoptions[@]}" .. -name "*.py" > "$PluginName-py.files"
if xgettext --no-wrap -L Python --from-code=UTF-8 -kpgettext:1c,2 -k_ngettext:1,2 --add-comments="TRANSLATORS:" -d "$PluginName" -s -f "$PluginName-py.files" -o "$PluginName-py.pot" && [[ -s "$PluginName-py.pot" ]]; then
	potok=1
fi
if [[ -n "$potok" ]]; then
	printf "Creating temporary file %s-cpp.pot\n" "$PluginName"
	# texts of the C++ part the user sees: SAPP_TR("...") (common.h); no
	# output file when there is no such text
	find "${findoptions[@]}" ../serviceapp \( -name "*.cpp" -o -name "*.h" \) > "$PluginName-cpp.files"
	xgettext --no-wrap -L C++ --from-code=UTF-8 -kSAPP_TR --add-comments="TRANSLATORS:" -d "$PluginName" -s -f "$PluginName-cpp.files" -o "$PluginName-cpp.pot" || potok=""
fi
if [[ -n "$potok" ]]; then
	printf "Merging to create: %s.pot\n" "$PluginName"
	if [[ -f "$PluginName-cpp.pot" ]]; then
		msgcat --no-wrap --use-first "$PluginName-py.pot" "$PluginName-cpp.pot" -o "$PluginName-all.pot" || potok=""
	else
		cp -- "$PluginName-py.pot" "$PluginName-all.pot"
	fi
fi
if [[ -n "$potok" ]] && msguniq --no-wrap --no-location -s -o "$PluginName.pot" "$PluginName-all.pot"; then
	"$localgsed" --in-place "$PluginName.pot" --expression=s/CHARSET/UTF-8/
else
	potok=""
fi
rm -f -- "$PluginName-py.pot" "$PluginName-cpp.pot" "$PluginName-all.pot" "$PluginName-py.files" "$PluginName-cpp.files"

# a failed xgettext / msgcat / msguniq leaves the old pot or one without
# strings: stop before the po files are merged with it (an empty pot drops
# every translation)
if [[ -z "$potok" ]] || ! grep -q '^msgid "..*"' "$PluginName.pot" 2> /dev/null; then
	printf "Error: no new %s.pot (xgettext, msgcat or msguniq failed) - the po files are not touched.\n" "$PluginName" >&2
	if [[ -f "$PluginName.pot.bak" ]]; then
		mv -- "$PluginName.pot.bak" "$PluginName.pot"
	else
		rm -f -- "$PluginName.pot"  # First run: no partial pot.
	fi
	exit 1
fi

# if nothing but the auto-generated POT-Creation-Date line differs from the
# previous pot, keep the previous one (no empty git diff); the languages are
# still processed: a new LANGS entry gets its .po, an out-of-sync .po is merged
if [[ -f "$PluginName.pot.bak" ]]; then
	grep -v '^"POT-Creation-Date:' "$PluginName.pot"     > "$PluginName.pot.new"
	grep -v '^"POT-Creation-Date:' "$PluginName.pot.bak" > "$PluginName.pot.old"
	if diff -q "$PluginName.pot.old" "$PluginName.pot.new" > /dev/null; then
		printf "No string changes (only POT-Creation-Date) - keeping the pot as it is.\n"
		mv -- "$PluginName.pot.bak" "$PluginName.pot"
	fi
	rm -f -- "$PluginName.pot.bak" "$PluginName.pot.old" "$PluginName.pot.new"
fi

failed=""
for lang in "${languages[@]}"; do
	po="$lang.po"
	if [[ -f "$po" ]]; then
		printf "Updating existing translation file %s\n" "$po"
		if ! msgmerge --backup=none --no-wrap --no-fuzzy-matching -s -U "$po" "$PluginName.pot"; then
			printf "Error: msgmerge failed for %s\n" "$po" >&2
			failed=1
			continue
		fi
		touch -- "$po"
		msgattrib --no-wrap --no-obsolete "$po" -o "$po"
	else
		printf "New file created: %s, please add it to github before commit\n" "$po"
		if ! msginit -l "$lang" -o "$po" -i "$PluginName.pot" --no-translator; then
			printf "Error: msginit failed for %s\n" "$po" >&2
			failed=1
			continue
		fi
	fi
	# the .mo files are built by make: only a check here
	if ! msgfmt -c -o /dev/null -- "$po"; then
		printf "Error: msgfmt -c failed for %s\n" "$po" >&2
		failed=1
	fi
done

if [[ -n "$failed" ]]; then
	exit 1
fi
printf "Po files update/creation from script finished!\n"
