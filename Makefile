CXX = g++
CXXFLAGS = -std=c++17 -O1 -Wall -Wextra
OBJ = main.o schema.o store.o rules.o views.o server.o

sippud: $(OBJ)
	$(CXX) $(OBJ) -o sippud -pthread

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) sippud
