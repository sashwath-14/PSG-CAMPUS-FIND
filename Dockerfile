
FROM gcc:13

WORKDIR /app

COPY server.c /app/server.c
COPY public /app/public

RUN gcc -std=c11 -O2 -Wall -Wextra server.c -o campus-find

ENV PORT=10000

EXPOSE 10000

CMD ["./campus-find"]
