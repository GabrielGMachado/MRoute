## Outros serviços e e-mail

```mroute src/weather.mroute
route GET /weather?{ city: string(1..60) } if public -> 200 { temp: float } {
  let r = fetch("https://api.tempo.com/v1/now", { query: { q: query.city, units: "metric" }, headers: { "X-Api-Key": env.WEATHER_KEY },
    timeout: seconds(5), cache: minutes(10) }) else fail 502 WeatherDown        // nulo: ninguém respondeu a tempo
  if (!r.ok) fail 502 WeatherDown
  let data = r.json as { main: { temp: float } } else fail 502 WeatherDown      // só os campos que interessam
  return { temp: data.main.temp }
}

route POST /ask { question: string(1..2000) } -> 200 { answer: string } {
  let r = fetch("https://api.anthropic.com/v1/messages", { method: "POST", safe: true, timeout: minutes(1),
    headers: { "x-api-key": env.AI_KEY, "anthropic-version": "2023-06-01" },
    body: { model: "claude-haiku-4-5", max_tokens: 500, messages: [{ role: "user", content: input.question }] } }) else fail 502 AiDown
  if (!r.ok) fail 502 AiDown
  return { answer: r.json.content[0].text as string ?? "" }
}
```

- Opções: `method`, `headers`, `query`, `body` (objeto ou lista vira JSON; texto e arquivo vão como estão), `form` (formulário, com arquivos também), `timeout`
  (10 s), `cache` (vale para uma pergunta igual, com os mesmos cabeçalhos), `safe`. A resposta: `r.status`, `r.ok`, `r.json`, `r.text`, `r.headers["x-total"]`, `r.file` (para guardar uma foto, por exemplo).
- Um GET cabe em qualquer rota ou função. Um POST que só pergunta, como o de um modelo de IA ou de uma busca, leva `safe: true`. O que cobra, cria ou manda
  algo vai em uma tarefa: `mroute guide tarefas`. Se o pedido quer a resposta do outro serviço na mesma chamada, e nada guardado quando ele falha,
  é `wait x(...) else fail 502 Nome`, que está lá. Não use `safe: true` nisso: com gente disputando o mesmo registro, a rota começa de novo e a chamada sai outra vez.
- O que se põe no endereço, `https://x.com/users/${nome}`, já sai codificado. Um endereço que veio de fora precisa do tipo `url`, e fora do `mroute run`
  não alcança a rede interna (`FETCH_INSIDE=10.1.0.0/16` abre uma): guardar o endereço dá certo, e a chamada é como se ninguém respondesse.
- O que quem chama pode não ver só vai para um endereço escrito no código, ou em `env`; para outro, como o de `input`, pede `reveal(...)`. Um `secret` também vai para o dono dele, com o
  endereço lido do mesmo registro. A resposta de um serviço que recebeu algo assim também pede `reveal(...)` para sair. Vale para e-mails e pastas.
- As chaves vêm de `env: { WEATHER_KEY: secret, PAY_URL: url = "https://api.pay.com" }`, no bloco `app`. A de cada cliente se guarda em um campo cifrado,
  `token: string(..200)? hidden encrypted`, que não serve em filtros (e pede a variável `DATA_KEY`).

Avisar um sistema do cliente, com tentativas e assinatura, sem declarar uma tarefa:

```
for h in Hook.all.list({ ownerId: order.ownerId }) {
  let body = text({ type: "order.paid", id: order.id })
  later fetch(h.address, { method: "POST", body, headers: { "Content-Type": "application/json", "X-Signature": hmac(h.secret, body) } })
}
```

E-mail: no bloco `app`, `mailFrom: "Loja <oi@loja.com>"`; em produção, a variável `SMTP_URL` (`smtps://usuario:senha@servidor:465`). Sem ela, `mroute run` só mostra.

```
sendEmail({ to: user.email, subject: `Pedido ${order.number}`, html: html`<p>Oi, <b>${user.name}</b>!</p>` })
```

- Sai depois que a rota grava, e não sai se ela falhar; tenta de novo sozinho. Também `text`, `cc`, `bcc`, `replyTo`, `attachments: [arquivo]`; `to` aceita uma lista.

```
test "o tempo e o e-mail" {
  let sent = fake GET "https://api.tempo.com/v1/now" -> 200 { main: { temp: 21.5 } }
  expect (GET /weather?city=Recife -> 200).temp == 21.5 && contains(sent[0].url, "q=Recife")
  fake GET "https://api.tempo.com/*" -> 500 "erro"        // `*` é qualquer pedaço; `-> null`, ninguém responde
  POST /signup { email: "ana@x.com", name: "Ana" } -> 201
  expect len(emails) == 1 && emails[0].to == "ana@x.com" && contains(emails[0].text, "Ana")
  let token = match(emails[0].text, /token=(\w+)/)[1]
}
```

`sent[0]` tem `method`, `url`, `headers`, `body` (o JSON, ou os campos do formulário) e `text`.
