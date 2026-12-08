FROM gcc:14

RUN apt-get update && apt-get install -y --no-install-recommends flex bison ca-certificates nodejs npm \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY package.json server.js ./
COPY public ./public
COPY PlainTalk_Final ./PlainTalk_Final
COPY ["ASSSIGNMENT_05 MIPS 5", "./ASSSIGNMENT_05 MIPS 5"]

EXPOSE 3000
ENV PORT=3000
CMD ["node", "server.js"]
