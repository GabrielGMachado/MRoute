## Pôr no ar

`mroute build` deixa em `build/bin/NOME` um programa só, para Linux, que não precisa do MRoute, do Go nem de mais nada instalado. Ele lê estas variáveis:

- `DATABASE_URL`: o Postgres. `AUTH_SECRET`: 32 caracteres ou mais, sorteados uma vez e guardados (`openssl rand -hex 32`); quem o troca derruba todas as sessões.
- `PORT`, se não for 8080. `PUBLIC_URL`, o endereço de fora, se a API manda links ou usa login por Google. `TRUST_PROXY`, quantos proxies há na frente. `SMTP_URL`, se manda e-mail.
- `env: { ... }` do `app`: o servidor não sobe se faltar uma, e diz qual.

A cada versão, nesta ordem: `NOME -migrate`, que cria e muda as tabelas e para antes de perder um dado, e depois `NOME`. `GET /healthz` responde 200 quando ele e o banco estão bem.

### Em um contêiner

`Dockerfile`, na pasta do projeto, com um `.dockerignore` que tem `build`, `.git` e `.env`:

```dockerfile
FROM python:3.13-slim AS build
RUN pip install --no-cache-dir --pre mroute
WORKDIR /app
COPY . .
RUN mroute build && cp build/bin/* /server

FROM debian:stable-slim
COPY --from=build /etc/ssl/certs/ca-certificates.crt /etc/ssl/certs/
COPY --from=build /server /server
USER nobody
CMD ["/server"]
```

Com `extern c`, a primeira etapa precisa de `RUN apt-get update && apt-get install -y gcc g++`, e a segunda, se for C++, de `libstdc++6`.

### Na Fly

`fly.toml`, ao lado dele. `gru` é São Paulo:

```toml
app = "NOME"
primary_region = "gru"

[env]
  TRUST_PROXY = "2"

[deploy]
  release_command = "/server -migrate"

[http_service]
  internal_port = 8080
  force_https = true
  auto_stop_machines = "stop"
  auto_start_machines = true
  min_machines_running = 0

[[http_service.checks]]
  method = "GET"
  path = "/healthz"
  interval = "30s"
  timeout = "5s"
  grace_period = "10s"
```

1. `fly apps create NOME` e `fly mpg create`, que cria o Postgres. Os dois podem ser cobrados: quem decide é a pessoa, e é ela quem faz o login.
2. `fly secrets set AUTH_SECRET=$(openssl rand -hex 32) DATABASE_URL="..."`, com o endereço **direto** do banco, que está na aba Connection dele: o outro passa por um PgBouncer, e as tarefas e o `live` usam `LISTEN`.
3. `fly deploy`. O `-migrate` roda antes de a versão nova atender; se ele falha, a antiga continua no ar.

- Com tarefa de hora marcada (`every`), `live` ou `later ... in`, use `min_machines_running = 1`: parada, a máquina não as roda.
- O disco da máquina some a cada versão. Os arquivos já ficam no banco; se forem muitos, `FILES_URL` com um balde S3.
- Antes de pôr dados de outras pessoas: `mroute test --postgres`, `mroute access` para ler quem vê e muda o quê, e cópias do banco ligadas.
