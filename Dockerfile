FROM alpine:3.20 AS build
RUN apk add --no-cache build-base cmake
WORKDIR /app
COPY . .
RUN cmake -S . -B /tmp/build -DCMAKE_BUILD_TYPE=Release && cmake --build /tmp/build -j

FROM alpine:3.20
RUN apk add --no-cache libstdc++
WORKDIR /srv
COPY --from=build /tmp/build/spot-http /usr/local/bin/spot-http
COPY public ./public
EXPOSE 8080
CMD ["spot-http","8080","public"]
