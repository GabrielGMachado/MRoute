## HTTP: nomes e formato dos erros, cabeçalhos, cookies, limites, cache e ambiente

No bloco `app`, uma opção por linha, só as que o pedido precisa:

```mroute src/app.mroute
app exemplo {
  roles: [admin, member]
  identity: User
  database: postgres
  env: { SITE_URL: url = "http://localhost:3000", MAIL_KEY: secret, MAX_ITEMS: int(1..50) = 10 }
  cors: [env.SITE_URL, "https://*.exemplo.com"]        // ou `any`, sem cookies
  session: cookie("sid")                               // o token também vale em um cookie; ou em um cabeçalho seu, `header("X-Session")`
  cookies: secure                                      // Secure mesmo sem https na frente; `[secure, strict]` também põe SameSite=Strict
  scheme: Token                                        // aceita também `Authorization: Token x`
  validation: 422                                      // em vez de 400, para corpo ou query que não valem
  errors: { message: error.message, code: error.code, errors: error.fields.map(f => f.message) }   // o corpo de todo erro
  codes: { ValidationFailed: "invalid_data", Unauthorized: "no_session", Forbidden: "forbidden", RouteNotFound: "not_found",
    MethodNotAllowed: RouteNotFound }                  // o nome que o pedido dá aos erros do servidor; sem aspas, é outro erro que responde no lugar
  before: check(request)                               // uma função sua, antes de tudo, em toda chamada
  maxBody: 64kb                                        // acima disso, 413; a rota muda o dela com `maxBody: 2mb`
  trim: true                                           // tira os espaços das pontas de todo texto que chega, antes de conferir
  times: seconds                                       // as horas saem sem a fração: 2026-01-31T10:00:00Z
  language: pt                                         // as frases dos erros: en, pt ou es
  unknownFields: refuse                                // um campo que o tipo não tem é 400, em vez de ignorado
}
```

- `env.MAX_ITEMS` se usa em qualquer lugar. Sem padrão, a variável é obrigatória para o servidor subir. Um `secret` nunca sai em uma resposta; comparar com
  ele (`headers.xAdminKey == env.ADMIN_KEY`) pode, e leva sempre o mesmo tempo. Nos testes cada variável já tem um valor.
- `error`, em `errors`, tem `status`, `code`, `message`, `fields` (cada um com `field`, `rule`, `message`) e `requestId`. Se o formato é maior, uma função:
  `errors: shape(error)`, com `fn shape(e: Failure) -> { ... }`. Se o corpo do erro é um texto no lugar do código, basta dar a frase em cada `fail`.
- O nome de um erro é o do pedido: `fail 409 AlreadyPaid`, `fail 409 ja_pago`, `fail 409 "already-paid"`. Depois da frase cabe um objeto com o que mais a resposta leva:
  `fail 423 locked "Espere" { headers: { "Retry-After": 30 } }`, `fail 422 dados_invalidos { fields: { cep: "não existe" } }`, `fail 409 no_stock { missing: list }`, que sai no
  corpo ao lado do código (em `errors`, é `error.data`). A frase pode ser qualquer texto, também o que uma `fn` devolve.
- Os erros que o servidor dá sozinho: `ValidationFailed` (400), `InvalidJson` (400), `Unauthorized` (401), `Forbidden` (403), `RouteNotFound` (404), `MethodNotAllowed` (405), `PayloadTooLarge` (413),
  `UnsupportedMediaType` (415), `RangeNotSatisfiable` (416, em um download), `TooManyRequests` (429), e o `TaskNotFound` de cada entidade.
- Em `codes` vale qualquer erro, `TaskNotFound: "not_found"` também, e dois casos que são `ValidationFailed` se você não disser outra coisa: `BadPath`, um valor do caminho que não
  serve (`BadPath: RouteNotFound` responde 404), e `NotObject`, um corpo vazio, ou que é JSON mas não um objeto (`NotObject: InvalidJson`). Nos testes serve o nome do pedido, `-> 400 invalid_data`,
  e `mroute test` diz no fim que erros ainda saem com o nome da linguagem.
- Com `trim: true`, a senha vale como foi digitada: `password: string(8..200) untrimmed`. Sem ela, `string(1..80) trim` é de um campo só.
- O nome de um campo é o do pedido: `user_id: int`, `"content-type": string` (lido com `input["content-type"]`).

```mroute src/check.mroute
fn check(r: Request) {                                 // r.method, r.path, r.ip, r.headers["user-agent"], com o nome em minúsculas
  header("X-Api-Version", "2")                         // vai em toda resposta
  let origin = r.headers["origin"]
  if (r.method != "GET" && origin != null && origin != env.SITE_URL) fail 403 origin_refused
}
```

```mroute src/shop.mroute
entity Order {
  tags: [string(1..20)](..10) = []
  allow read, create: public
}

route POST /orders { tags: Order.tags } if public -> 201 Order {
  headers: { "X-Trace-Id"?: string, idempotencyKey: string(1..80) }   // idempotencyKey é Idempotency-Key
  cookies: { theme?: string }
  if (len(input.tags) > 5) fail 409 too_many `no máximo ${5} etiquetas`
  let order = Order.create(input)
  header("Location", `/orders/${order.id}`)
  cookie("theme", cookies.theme ?? "dark", days(30))
  return order
}

route GET /orders/{order: Order} if public -> 200 Order {
  cache: minutes(5)                          // Cache-Control e ETag; quem já tem recebe 304. `seconds(0)` só pergunta se mudou
  return order
}

route GET /go?{ next?: string } if public -> 302 {
  return redirect(localPath(query.next ?? "/") ?? "/")   // um endereço que veio de quem chama só serve se for daqui
}
```

- `rate: 5/minute` conta por pessoa; em rota pública, por endereço (em IPv6, por rede). Com um proxy na mesma máquina ou na rede interna, o endereço vem de `X-Forwarded-For`, sozinho.
  Se o proxy tem endereço público, como a Cloudflare, ou há mais de um na frente do servidor, defina a variável `TRUST_PROXY` com quantos são: sem isso, todos dividem o mesmo limite, e o log avisa.
- Sessão em cookie, com `session: cookie`: `startSession(user.id, user.role)` no login e `endSession()` na saída. O servidor cuida de `HttpOnly`,
  `SameSite` e `Secure`, e recusa a chamada que vem de outro site.
- `return redirect(x)` pede `-> 301`, `302`, `303`, `307` ou `308`, sem tipo.
- `Location` e os outros cabeçalhos escritos com `header("Nome", valor)` entram no contrato e no CORS sozinhos.
