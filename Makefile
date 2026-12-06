CXX := g++
MPICXX := mpic++
CXXFLAGS := -std=c++17 -Wall -Wextra -pedantic
ACCCXX := $(CXX)
ACCFLAGS := $(CXXFLAGS) -fopenacc

HEADERS := $(wildcard include/*.hpp)

.PHONY: all sequencial mpi openacc clean

all: sequencial mpi openacc

sequencial: log-sequencial

mpi: log-mpi

openacc: log-openacc

log-sequencial: src/sequencial.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $< -o $@

log-mpi: src/mpi.cpp $(HEADERS)
	$(MPICXX) $(CXXFLAGS) -DOMPI_SKIP_MPICXX $< -o $@

log-openacc: src/openacc.cpp $(HEADERS)
	$(ACCCXX) $(ACCFLAGS) $< -o $@

clean:
	rm -f log-sequencial log-mpi log-openacc log-paralelo