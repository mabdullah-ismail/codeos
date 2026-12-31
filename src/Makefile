CXX ?= g++
CXXFLAGS ?= -O2 -g

codeos-run: codeos-run.cpp
	$(CXX) -std=c++17 -Wall -Wextra $(CXXFLAGS) $(LDFLAGS) -o $@ $<

clean:
	rm -f codeos-run
