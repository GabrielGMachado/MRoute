## HTTP: cabeçalhos, cookies, erros, cache e ambiente

No bloco `app`, uma opção por linha, só as que o pedido precisa:

```mroute src/app.mroute
app exemplo {
  roles: [admin, member]
  identity: User
  database: postgres
  env: { SITE_URL: url = "http://localhost:3000", MAIL_KEY: secret, MAX_ITEMS: int(1..50) = 10 }
  cors: [env.SITE_URL, "https://*.exemplo.com"]        // ou `any`, sem cookies
  session: cookie("sid")                               // o token também vale em um cookie; `cookie`, sozinho, escolhe o nome
  scheme: Token                                        // aceita também `Authorization: Token x`
  validation: 422                                      // em vez de 400, para corpo ou query que não valem
  errors: { message: error.message, code: error.code, errors: error.fields.map(f => f.message) }   // o corpo de todo erro
  language: pt                                         // as frases dos erros: en, pt ou es
  unknownFields: refuse                                // um campo que o tipo não tem é 400, em vez de ignorado
}
```

- `env.MAX_ITEMS` se usa em qualquer lugar. Sem padrão, a variável é obrigatória para o servidor subir. Um `secret` nunca sai em uma resposta; comparar com
  ele (`headers.xAdminKey == env.ADMIN_KEY`) pode, e leva sempre o mesmo tempo. Nos testes cada variável já tem um valor.
- `error`, em `errors`, tem `status`, `code`, `message`, `fields` (cada um com `field`, `rule`, `message`) e `requestId`. Se o formato é maior, uma função:
  `errors: shape(error)`, com `fn shape(e: Failure) -> { ... }`. Se o corpo do erro é um texto no lugar do código, basta dar a frase em cada `fail`.
- O nome de um campo é o do pedido: `user_id: int`, `"content-type": string` (lido com `input["content-type"]`).

```mroute src/shop.mroute
entity Order {
  tags: [string(1..20)](..10) = []
  allow read, create: public
}

route POST /orders { tags: Order.tags } if public -> 201 Order {
  headers: { "X-Trace-Id"?: string, idempotencyKey: string(1..80) }   // idempotencyKey é Idempotency-Key
  cookies: { theme?: string }
  if (len(input.tags) > 5) fail 409 TooMany `no máximo ${5} etiquetas`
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
