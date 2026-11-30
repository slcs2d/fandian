FROM node:24-alpine
WORKDIR /app
COPY server.cjs ui.js index.html style.css ./
USER node
CMD ["node","server.cjs","--hosted"]
