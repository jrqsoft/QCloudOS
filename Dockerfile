FROM ubuntu:24.04 AS builder
RUN apt-get update && apt-get install -y --no-install-recommends \
    gcc libc6-dev make python3 binutils \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN make all static

FROM alpine:3.20
COPY --from=builder /src/build/qcos-demo-static /usr/local/bin/qcos-demo
COPY --from=builder /src/build/mod_real.qos /opt/qcos/mod_real.qos
COPY --from=builder /src/build/sistema.qos /opt/qcos/sistema.qos
WORKDIR /opt/qcos
ENTRYPOINT ["/usr/local/bin/qcos-demo"]
