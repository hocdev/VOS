.PHONY: all clean

all: vos-browser

vos-browser: main.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -D_FORTIFY_SOURCE=2 -std=c++17 -O2 -Wall -Wextra -Wpedantic -fstack-protector-strong -fPIE main.cpp $(LDFLAGS) -pie -Wl,-z,relro,-z,now -o $@

clean:
	rm -f vos-browser
