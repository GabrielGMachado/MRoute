## Valores: todas as funções e comandos

- Nulo: `x else fail 404 Nome`, `x ?? padrão`, `if (x != null) { ... }`, ou `if (x == null) fail 404 Nome`, e dali em diante `x` não é nulo. `a?.b.c` para no
  primeiro nulo, como em TypeScript.
- Laços: `for x in lista`, `for x, i in lista`, `for i in range(5)`, `while (x > 0) { ... }`, `break`, `continue`. Uma `var` tem o tipo do que entra, também em `var nomes = []` e
  `var ultimo = null`. Não há `class`, `import`, `try` nem `await`.
- Tempo: `now()`, `today()`, `now() + hours(24)` (ou `seconds`, `minutes`, `days`), `addMonths(dia, 1)`, `date(instante)`, `time(dia)`, `parseDate(texto)` (nulo se não
  for um dia); `a - b > minutes(5)`; quantos dias entre dois, `floor((b - a) / days(1))`. Partes, também em um filtro: `year(d)`, `month(d)` (1 a 12), `day(d)`,
  `weekday(d)` (domingo é 0), `hour(t)`, `minute(t)`. O dia e a hora são os do `timezone` do app, `timezone: "America/Sao_Paulo"`; sem ele, UTC. Para uma pessoa ler,
  `format(t, "dd/MM/yyyy HH:mm")`; em um `select`, `month: format(createdAt, "yyyy-MM")`.
- Uma duração em número: `ceil((x - now()) / seconds(1))` são os segundos que faltam. Um código que ninguém adivinha: `randomCode()`, de 22 letras, ou `randomCode(40)`.
- Texto: `` `${a} b` ``, `len`, `lower`, `upper`, `trim`, `contains`, `search`, `startsWith`, `endsWith`, `replace`, `split`, `slice(s, 0, 10)`, `slice(s, -4)` (as últimas), `repeat(s, 3)`, `padStart(s, 3, "0")`,
  `text(x)` (de um objeto, o JSON), `urlEncode(s)`, `parseJson(s)`, `sha256(s)`, `hmac(segredo, s)`, `base64(s)`, `fromBase64(s)`, `uuid()`. Com um padrão: `matches(s, /^a/i)`,
  `replace(lower(titulo), /[^a-z0-9]+/, "-")` (todas as vezes), `split(s, /,\s*/)`, e `let m = match(s, /(\d+) (.*)/)`, nulo ou a lista com tudo o que casou, `m[0]`, e cada grupo, `m[1]`.
- Números: `min`, `max`, `abs`, `parseInt`, `parseFloat` (nulos se não for um número), `float(x)`, `round(x, 2)`, `toFixed(x, 2)` (o texto 3.50), `sqrt`, `pow`, `ln`, `sin`..., `randomInt(1, 6)`. Para `int` ou
  `money`, diga como arredondar, e a conta sai exata: `floor(total * 15 / 100)`, `round(a / b)`, `ceil(a / b)`. Dividir por algo que pode ser zero não compila:
  `n == 0 ? 0 : total / n`.
- Nada passa calado do limite de um campo. Se a conta pode passar, `LIMIT_UNHANDLED` pede a resposta: `require stock >= 0 else 409 OutOfStock` na entidade,
  `if (p.stock < n) fail 409 OutOfStock` antes, ou `max(x, 0)`, `min(x, 5)`, `slice(s, 0, 80)`. O parâmetro de uma `fn` que vai para um campo com limite leva o tipo dele, `title: Task.title`.
- Listas: `map`, `filter`, `find`, `sum`, `any`, `all`, `includes`, `sortBy(x => x.nome)`, `sortByDesc`, `slice`, `len`, `max(x => x.nota)`, `min` e `avg` (nulos em uma lista
  vazia), `concat`, `[...a, b]`, `flat`, `unique`, `reverse`, `join`, `groupBy`, `push`, `pop` e `shift` (em `var`), `lista[0]` (pode ser nulo). Para desempatar uma ordem,
  `l.sortBy([pontos.desc, nome.asc])`, ou, com contas, `l.sortBy(x => [(x.gols - x.contra).desc, x.nome])`.
- A função de uma lista é uma conta, `x => x.a * 2`, usa a posição, `(x, i) => i + 1`, ou tem passos, `x => { let y = ...; if (y > 3) return 0; return y }`. Ela pode olhar
  o banco: escreva do jeito direto, e o servidor busca de uma vez para a lista inteira,
  `options.map(o => { text: o.text, votes: Vote.all.count({ optionId: o.id }), who: Vote.all.list({ optionId: o.id }).map(v => v.user.name) })`.
- Um laço, ou um `map`, que só cria registros de uma entidade grava todos de uma vez, no fim, e milhares custam quase o mesmo que um. Se ele também buscar, mudar ou chamar uma `extern fn`,
  vai um por um: faça essas contas antes, em outra lista.
- Senha e token: `hashPassword(senha)`, `checkPassword(senha, hash)` (com hash nulo, é falso) e `issueToken(id, papel)`, um JWT que vai em `Authorization: Bearer` e vale 12 horas (`tokenHours: 8`, no
  `app`). Um login recusado demora o mesmo com e-mail que existe ou não. Um token que se procura depois, como o de trocar a senha, guarda-se com `hashKey(token)`:
  `Reset.all.find({ hash: hashKey(input.token) }) else fail 400 BadToken`.
