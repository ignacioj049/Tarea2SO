CXX      = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -pthread
# control_atomico_rw.cpp (Parte II) se incluye solo si existe.
SRC      = rw.cpp rw_common.cpp monitor_rw.cpp verificador.cpp $(wildcard control_atomico_rw.cpp)
HDR      = $(wildcard *.h)

all: rw

rw: $(SRC) $(HDR)
	$(CXX) $(CXXFLAGS) $(SRC) -o rw

# Version con ThreadSanitizer para buscar carreras de datos (no prueba correccion).
rw_tsan: $(SRC) $(HDR)
	$(CXX) -std=c++17 -O1 -g -Wall -Wextra -pthread -fsanitize=thread $(SRC) -o rw_tsan

# Prueba separada del verificador (tiene su propio main).
test_verificador: test_verificador.cpp verificador.cpp rw_common.cpp $(HDR)
	$(CXX) $(CXXFLAGS) test_verificador.cpp verificador.cpp rw_common.cpp -o test_verificador

test: test_verificador
	./test_verificador

clean:
	rm -f rw rw_tsan test_verificador

.PHONY: all test clean
