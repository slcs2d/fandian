FROM golang:1.24-alpine AS build
WORKDIR /src
COPY go.mod go.sum ./
RUN go mod download && go mod verify
COPY *.go ./
RUN go test ./... && CGO_ENABLED=0 go build -trimpath -o /gateway .
FROM alpine:3.22
RUN apk add --no-cache ca-certificates
COPY --from=build /gateway /gateway
USER 65532:65532
ENTRYPOINT ["/gateway"]
