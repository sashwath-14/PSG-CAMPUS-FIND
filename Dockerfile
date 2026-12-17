FROM gcc:13
WORKDIR /app
COPY . .
RUN gcc -std=c11 -O2 -Wall -Wextra -D_POSIX_C_SOURCE=200809L server.c -o campus-find
ENV PORT=8080
EXPOSE 8080
CMD ["./campus-find"]
