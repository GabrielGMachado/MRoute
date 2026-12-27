## Entrar com outra conta, chaves de API, webhooks e repetição

Quem entra por outro provedor. Em `src/app.mroute`:

```mroute src/app.mroute
app exemplo {
  roles: [admin, member]
  identity: User
  database: postgres
  session: cookie                               // quem entra por GET /login/google sai com a sessão em um cookie
  env: { GOOGLE_ID: string = "id", GOOGLE_SECRET: secret, AUTH0_API: string = "https://api.exemplo.com", HOOK_SECRET: secret, PORTAL_KEY: secret }
  providers: {
    google: { id: env.GOOGLE_ID, secret: env.GOOGLE_SECRET }           // também microsoft, github, ou qualquer nome com `issuer`
    auth0: { issuer: "https://x.auth0.com/", audience: env.AUTH0_API }  // os tokens que ele emite valem em Authorization
    portal: { secret: env.PORTAL_KEY, audience: "obras", subject: "email" }   // um sistema da própria empresa, que assina com uma chave que você também tem (HS256)
  }
  enter: enter                                  // acha, ou cria, a pessoa daqui
  keys: ApiKey.hash                             // chaves de API, em X-API-Key ou em Authorization
}
```

```mroute src/users.mroute
entity User {
  login: string(..400) unique
  name: string(1..200)
  email: email?
  role: Role = "member"
  allow read, update: id == auth.id
}

fn enter(who: Claims) -> User {          // who.id é estável; who.email só vem se o provedor o confirmou
  return User.all.find({ login: who.id }) ?? User.all.create({ login: who.id, name: who.name ?? "Sem nome", email: who.email })
}

entity ApiKey {
  ownerId: id(User) = auth.id cascade
  name: string(1..60)
  hash: string secret unique
  scopes: ["read" | "write"] = ["read"]
  expiresAt: time?
  allow read, create, delete: ownerId == auth.id
  allow auth: expiresAt == null || expiresAt > now() else 401 KeyExpired
}

route POST /keys ApiKey { name, scopes? } -> 201 { id: id(ApiKey), key: string } {
  if (auth.key != null) fail 403 KeysNeedLogin   // senão, uma chave só de leitura criaria outra de escrita, e uma que vence, outra sem prazo
  let key = randomCode()
  let saved = ApiKey.create({ ...input, hash: hashKey(key) })   // sempre o mesmo para a mesma chave: dá para procurar por ele
  return { id: saved.id, key }                  // só aparece aqui
}

route POST /things -> 204 {
  if (auth.key != null && !auth.key.scopes.includes("write")) fail 403 MissingScope   // auth.key é nulo para quem veio com um token
}

// Um webhook: github, stripe, slack, standard, ou o cabeçalho, signed("X-Signature", env.HOOK_SECRET).
route POST /hooks/github { action: string } if signed(github, env.HOOK_SECRET) -> 204 {
  headers: { "X-GitHub-Event": string }
  if (headers["X-GitHub-Event"] == "ping") return
}

entity Charge { amount: int(1..), allow read, create: public }

route POST /charges Charge { amount } if public -> 201 Charge {
  headers: { idempotencyKey?: string(16..80) } // aberta a todos, a chave precisa ser longa: quem a repete recebe a mesma resposta
  once: headers.idempotencyKey                  // a mesma chave de novo recebe a mesma resposta, sem gravar outra vez; com outro corpo, 422 KeyReused
  return Charge.create(input)
}
```

- Uma sessão que dá para listar e encerrar é uma chave: uma entidade com o `hash`, em `keys`, e no login `cookie("sid", key, days(30))` ou `return { token: key }`. Ela vale onde
  `session: cookie("sid")` ou `session: header("X-Session")` disser, e apagar o registro encerra. Quem confere é o servidor, antes de olhar o corpo.
- O que o token diz a mais está em `auth.claims`, no corpo das rotas: `if (!(auth.claims?.staff as bool ?? false)) fail 403 staff_only`; em `enter`, em `who.claims`. Nos testes, `as portal { email: "ana@x.com", staff: true }`.
- **Supabase**, Firebase, Clerk e outros que cuidam do cadastro: `supabase: { issuer: "https://REF.supabase.co/auth/v1", audience: "authenticated" }`. Se o id que ele dá é o mesmo da sua tabela de pessoas,
  `fn enter(who: Claims) -> Profile { return Profile.all.find({ id: who.userId }) else fail 401 unauthorized }`: `who.userId` é o `sub` como id, e nulo se não tem a forma de um.
- Em `portal`, só `secret` é obrigatório, e o nome da variável é o que o pedido der. `subject` é o campo do token que diz quem é a pessoa, se não for `sub`, e vira `who.id`.
- `GET /login/google?next=/painel` manda a pessoa ao provedor e a traz de volta a `next` (com `?error=...`, se não deu). Em produção, `PUBLIC_URL` diz o endereço da API; cadastre
  lá `PUBLIC_URL/login/google/callback`. Um aplicativo que já tem o token do provedor o troca com `verifyToken(google, input.idToken)`, nulo se não vale.
- O formato da Stripe em outro cabeçalho: `signed("Pay-Signature", stripe, env.PAY_KEY)`. Chamada sem assinatura, com ela errada ou velha, é 401 `InvalidSignature`. Para um evento que chega duas vezes, `once: input.id`.
- Nos testes: `as google { email: "ana@x.com", name: "Ana" }`; as chamadas a rotas `signed` já vão assinadas, a não ser quando se espera 401.
