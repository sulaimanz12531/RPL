FROM gcc:13

WORKDIR /app
COPY . .

RUN g++ -std=c++17 -O2 main.cpp rules.cpp schema.cpp server.cpp store.cpp views.cpp -o server -lpthread

EXPOSE 8080
CMD ["./server"]
