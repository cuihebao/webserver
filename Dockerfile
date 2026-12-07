# 构建阶段
FROM gcc:13 AS builder
WORKDIR /app
RUN apt-get update && apt-get install -y --no-install-recommends libcurl4-openssl-dev \
    && rm -rf /var/lib/apt/lists/*
COPY main.cpp ssq_data.h ./
RUN g++ -O2 -std=c++17 -pthread -static-libstdc++ -static-libgcc main.cpp -o server -lcurl

# 运行阶段
FROM debian:bookworm-slim
WORKDIR /app
RUN apt-get update && apt-get install -y --no-install-recommends libcurl4 ca-certificates \
    && rm -rf /var/lib/apt/lists/*
COPY --from=builder /app/server .
CMD ["./server"]