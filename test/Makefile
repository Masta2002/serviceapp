all: explore_m3u8 log_mask

.PHONY: all explore_m3u8 log_mask

explore_m3u8:
	$(CXX) -g -DNO_PYTHON -DNO_UCHARDET -I. -I../src/serviceapp/ ../src/serviceapp/wrappers.cpp ../src/serviceapp/m3u8.cpp ../src/serviceapp/common.cpp -lssl -lcrypto explore_m3u8.cpp -o explore_m3u8

log_mask:
	$(CXX) -g -Wall -DNO_PYTHON -DNO_UCHARDET -I../src/serviceapp/ ../src/serviceapp/common.cpp log_mask.cpp -o log_mask
