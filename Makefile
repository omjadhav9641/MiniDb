CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra

minidb: src/main.cpp src/btree.h src/sql.h src/db.h
	$(CXX) $(CXXFLAGS) -o $@ src/main.cpp

test: tests/test_all.cpp src/btree.h src/sql.h src/db.h
	$(CXX) $(CXXFLAGS) -Isrc -o test_all tests/test_all.cpp
	./test_all

clean:
	rm -rf minidb test_all data

.PHONY: test clean
