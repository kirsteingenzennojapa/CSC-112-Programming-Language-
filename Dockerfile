FROM gcc:14

RUN apt-get update && apt-get install -y --no-install-recommends flex bison ca-certificates nodejs npm \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY package.json server.js mips64.js ./
COPY public ./public
COPY PlainTalk_Final ./PlainTalk_Final

EXPOSE 3000
ENV PORT=3000
CMD ["node", "server.js"]
