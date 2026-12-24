FROM denoland/deno:2.1.4

WORKDIR /app

COPY apps/cloud-auth/deno.json ./
COPY apps/cloud-auth/main.ts ./
COPY apps/cloud-auth/src ./src
COPY apps/cloud-auth/sql ./sql
COPY apps/cloud-auth/scripts ./scripts
COPY web/dist ./web/dist

ENV PORT=8080
ENV WEB_DIST_DIR=/app/web/dist

RUN deno cache main.ts

USER deno
EXPOSE 8080

CMD ["run", "--allow-net", "--allow-env", "--allow-read", "main.ts"]
