## Formatos: texto, HTML, XML, CSV e formulários

O formato vai antes do tipo. Os erros continuam em JSON.

```mroute src/pages.mroute
entity Product {
  name: string(1..80)
  link: string(..200) = ""
  price: money = 0
  allow read, create: public
}

fn layout(title: string, body: html) -> html {
  return html`<!doctype html><html><head><title>${title}</title></head><body>${body}</body></html>`
}

route GET /products?{ q?: string } if public -> 200 html {
  let list = Product.list(p => search(p.name, query.q), { orderBy: name.asc })
  return layout("Produtos", html`<ul>${list.map(p => html`<li title="${p.name}"><a href="${p.link}">${p.name}</a></li>`)}</ul>
    <script>const nomes = ${list.map(p => p.name)}</script>`)
}

route GET /products.csv if public -> 200 csv [Product] {   // uma linha por item, com os nomes na primeira
  download("produtos.csv")                                 // o navegador guarda, em vez de mostrar
  return Product.list({}, { orderBy: name.asc })
}

// O CSV pode vir com vírgula, ponto e vírgula ou tab.
route POST /products/import csv [{ name: Product.name, price: float(0..) }](1..1000) if public -> 200 { created: int } {
  for row in input { Product.create({ name: row.name, price: money(row.price * 100) }) }
  return { created: len(input) }
}

// Um formulário, urlencoded ou multipart.
route POST /contact form { email: email, subject: string(1..80), copy: bool = false, tags?: [string](..5) } if public
  -> 200 text = `recebido de ${input.email}`

route POST /soap text(..64kb) if public -> 200 xml "application/soap+xml" {   // o corpo como veio
  let doc = parseXml(input) else fail 400 BadXml
  let name = doc.order.name as string else fail 400 BadXml
  return xml`<?xml version="1.0"?><reply id="${doc.order["@id"] as string ?? ""}">${name}</reply>`
}
```

- Em `` html`...` `` e `` xml`...` `` todo valor entra como texto, e nunca vira marca nem comando. Ele cabe entre as marcas, em um atributo com aspas e, em um `<script>`, como
  dado. Um pedaço que é HTML vem de outro `` html`...` ``; uma lista, de `lista.map(x => html`...`)`; nada, de `x ? html`...` : ""`.
- Um CSV que veio dentro de outro campo: `parseCsv(texto)`, uma lista de mapas com os nomes da primeira linha, `linha["Unit Price"]`, ou nulo (também com mais de 1000 colunas).
- No teste, um corpo de texto vai entre aspas: `POST /soap "<order id='7'/>\n" -> 200`.
- HTML que já está pronto em um texto, sem escapar nada: `-> 200 text "text/html"`, e só se quem o escreveu pode mandar no seu site.
- Outro tipo de conteúdo vai entre aspas: `-> 200 text "text/calendar"`, `-> 200 json "application/hal+json" { ... }`.
- Em `parseXml`, cada elemento é um campo, um que se repete é uma lista, `@id` é um atributo, e `#text`, o texto de quem também tem atributos.
