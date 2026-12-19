/* Development test. The delivered HTML has no Playwright or Chromium dependency. */
const assert = require("node:assert/strict");
const { readFileSync } = require("node:fs");
const path = require("node:path");
const { after, before, test } = require("node:test");
const { pathToFileURL } = require("node:url");
const { chromium } = require("playwright");

const results = path.resolve(__dirname, "..");
const html = path.join(results, "advanced-viewer.html");
const fixture = path.join(results, "results/advanced-viewer-v1.json");
const original = readFileSync(fixture);
const reference = JSON.parse(original);
let browser;
let localNavigationBlocked = false;

before(async () => {
  browser = await chromium.launch({ executablePath: process.env.CHROMIUM || undefined });
});
after(async () => {
  await browser?.close();
  assert.deepEqual(readFileSync(fixture), original);
});

async function session(t, viewport = { width: 1300, height: 900 }) {
  const context = await browser.newContext({ offline: true, viewport });
  const errors = [];
  const network = [];
  t.after(async () => {
    await context.close();
    assert.deepEqual(errors, [], "No uncaught exceptions");
    assert.deepEqual(network, [], "No HTTP or HTTPS requests");
  });
  async function trackedPage() {
    const page = await context.newPage();
    page.on("pageerror", error => errors.push(error.message));
    page.on("request", request => {
      if (/^https?:/i.test(request.url())) network.push(request.url());
    });
    return page;
  }
  let page = await trackedPage();
  if (!localNavigationBlocked) {
    try {
      await page.goto(pathToFileURL(html).href);
      return page;
    } catch (error) {
      if (!error.message.includes("ERR_BLOCKED_BY_ADMINISTRATOR")) throw error;
      localNavigationBlocked = true;
      t.diagnostic("Managed Chromium refused file:// navigation. Testing the exact HTML bytes in about:blank.");
      await page.close();
      page = await trackedPage();
    }
  }
  await page.setContent(readFileSync(html, "utf8"));
  return page;
}

async function load(page, file = fixture) {
  await page.locator("#file-input").setInputFiles(file);
  await page.locator("#workspace-view").waitFor();
}

function jsonFile(data) {
  return { name: "test.json", mimeType: "application/json", buffer: Buffer.from(JSON.stringify(data)) };
}

async function reject(page, input, message) {
  await page.locator("#file-input").setInputFiles(input);
  await page.locator("#load-error").waitFor();
  assert.match(await page.locator("#error-message").textContent(), message);
  assert.equal(await page.locator("#workspace-view").isVisible(), false);
  assert.equal(await page.locator("#form-list").isVisible(), false);
  assert.equal(await page.locator("#entries article").count(), 0);
}

test("Lokaler Dateidialog, Originaldatensatz und Startformular", async t => {
  const page = await session(t);
  const [dialog] = await Promise.all([
    page.waitForEvent("filechooser"),
    page.getByRole("button", { name: "JSON-Datei öffnen" }).click()
  ]);
  await dialog.setFiles(fixture);
  await page.locator("#workspace-view").waitFor();
  assert.equal(await page.locator("#file-name").textContent(), path.basename(fixture));
  assert.equal(await page.locator("#form-id").textContent(), "0x0001");
  assert.equal(await page.locator("#form-title").textContent(), "Advanced Settings");
  assert.equal(await page.locator("#previous").isDisabled(), true);
  assert.match(await page.locator("#nav-count").textContent(), /35 Forms/);
});

test("Vorwärts über alle 35 Forms, rückwärts und gezielter Verweis", async t => {
  const page = await session(t);
  await load(page);
  const nav = await page.locator("#form-list button").evaluateAll(items => items.map(item => item.dataset.formId));
  assert.deepEqual(nav, reference.forms.map(form => form.id));
  for (const [index, form] of reference.forms.entries()) {
    if (index > 0) await page.locator("#next").click();
    assert.equal(await page.locator("#form-id").textContent(), form.id);
    assert.deepEqual(await page.locator("#entries article").evaluateAll(items =>
      items.map(item => item.dataset.statementId)), form.statement_ids);
    assert.equal(await page.locator("#entries .structure-issue").count(), 0, form.id);
  }
  assert.equal(await page.locator("#next").isDisabled(), true);
  await page.locator("#previous").click();
  assert.equal(await page.locator("#form-id").textContent(), reference.forms.at(-2).id);
  await page.locator('[data-form-id="0x0001"]').click();
  await page.locator('[data-statement-id="Q000F"]').getByRole("button").click();
  assert.equal(await page.locator("#form-id").textContent(), "0x0002");
});

test("Sprachumschaltung, ausbleibende Übersetzungen und echte Leertexte", async t => {
  const page = await session(t);
  await load(page);
  for (const [language, title] of [
    ["fr-FR", "Paramètres avancés"], ["ja-JP", "アドバンスト設定"],
    ["ko-KR", "고급 설정"], ["en-US", "Advanced Settings"]
  ]) {
    await page.locator("#language").selectOption(language);
    assert.equal(await page.locator("#form-title").textContent(), title);
    assert.equal(await page.locator("#form-title span").getAttribute("lang"), language);
  }
  assert.match(await page.locator('[data-statement-id="Q0001"] .help').textContent(), /Leerer Text \(Token 0x030B\)/);
  await page.locator("#next").click();
  const entry = page.locator('[data-statement-id="Q0025"]');
  for (const language of ["fr-FR", "ja-JP", "ko-KR"]) {
    await page.locator("#language").selectOption(language);
    assert.equal(await page.locator("#form-id").textContent(), "0x0002");
    assert.equal(await entry.locator("h3").textContent(), "Übersetzung fehlt (Token 0x003D)");
    assert.match(await entry.locator(".help").textContent(), /Übersetzung fehlt \(Token 0x003E\)/);
  }
  await page.locator("#language").selectOption("en-US");
  assert.equal(await entry.locator("h3").textContent(), reference.strings["en-US"]["0x003D"]);
});

test("Fragefelder und unbekannte Gerätewerte bleiben von Defaults getrennt", async t => {
  const page = await session(t);
  await load(page);
  const entry = page.locator('[data-statement-id="Q2714"]');
  assert.equal(await entry.locator("h3").textContent(), "Select Language");
  assert.equal(await entry.locator(".help").textContent(), "Hilfe Select Language");
  assert.equal(await entry.locator(".chip").textContent(), "ONE_OF");
  assert.match(await entry.locator(".storage-value").textContent(), /VarStore 0x0001 · Setup.*Byteoffset 0x02CC/);
  assert.ok(reference.defaults.some(item => item.question_id === "Q2714" && item.value.hex === "0x00"));
  assert.equal(await entry.locator(".current-value").textContent(), "Gerätewert nicht erfasst");
  const values = await page.locator(".current-value").allTextContents();
  assert.ok(values.length > 1 && values.every(value => value === "Gerätewert nicht erfasst"));
});

test("Schema, Version, beschädigtes JSON und Neustart nach Fehler", async t => {
  const page = await session(t);
  await load(page);
  await reject(page, jsonFile({ ...reference, schema: "other" }), /Unbekanntes Schema/);
  await reject(page, jsonFile({ ...reference, schema_version: 2 }), /Schema-Version.*2/);
  await reject(page, { name: "defekt.json", mimeType: "application/json", buffer: Buffer.from('{"schema":') },
    /kein gültiges JSON/);
  await reject(page, jsonFile({ ...reference, forms: [reference.forms[1]] }), /Startformular 0x0001 fehlt/);
  await load(page);
  assert.equal(await page.locator("#form-id").textContent(), "0x0001");
  assert.equal(await page.locator("#load-error").isVisible(), false);
});

test("Unbekannte Knoten, unzugeordnete Knoten und gestaffeltes Inventar", async t => {
  const page = await session(t);
  await page.locator("#file-input").setInputFiles(jsonFile({
    ...reference,
    forms: reference.forms.map((form, index) => index === 0
      ? { ...form, statement_ids: [...form.statement_ids, "node-test", "unresolved-ref"] } : form),
    statements: [...reference.statements, { id: "unlisted-test", kind: "TEXT", prompt_token: "0x0004", help_token: null }],
    ifr_nodes: [...reference.ifr_nodes,
      { id: "node-test", kind: "UNKNOWN", opcode: "0xFE", parent_id: reference.forms[0].node_id, raw_hex: "fe02" },
      { id: "orphan-test", kind: "VENDOR_OPCODE", opcode: "0xFD", parent_id: "missing-parent", raw_hex: "fd02" }]
  }));
  await page.locator("#workspace-view").waitFor();
  assert.equal(await page.locator('[data-statement-id="node-test"] h3').textContent(), "IFR-Knoten UNKNOWN");
  assert.equal(await page.locator('[data-statement-id="unresolved-ref"] h3').textContent(), "Nicht zugeordnete Referenz");
  await page.locator("#inventory > summary").click();
  await page.locator("#inventory-filter").selectOption("unknown");
  const unknown = page.locator("#inventory-results");
  assert.match(await unknown.textContent(), /node-test.*fe02/s);
  assert.match(await unknown.textContent(), /orphan-test.*fd02/s);
  await page.locator("#inventory-filter").selectOption("unassigned");
  assert.equal(await unknown.locator('[data-node-id="orphan-test"]').count(), 1);
  await page.locator("#inventory-filter").selectOption("unlisted");
  assert.equal(await unknown.locator('[data-node-id="unlisted-test"]').count(), 1);
  await page.locator("#inventory-filter").selectOption("all");
  assert.equal(await page.locator("#inventory-count").textContent(), "1–40 von 6690");
  await page.locator("#inventory-next").click();
  assert.equal(await page.locator("#inventory-count").textContent(), "41–80 von 6690");
});

test("Importierte Texte bleiben Text und lösen keine Netzwerkzugriffe aus", async t => {
  const page = await session(t);
  const literal = '<img src="https://invalid.example/x" onerror="alert(1)">';
  await page.locator("#file-input").setInputFiles(jsonFile({
    ...reference,
    strings: { ...reference.strings, "en-US": { ...reference.strings["en-US"], "0x0003": literal } }
  }));
  await page.locator("#workspace-view").waitFor();
  assert.equal(await page.locator("#form-title").textContent(), literal);
  assert.equal(await page.locator("img").count(), 0);
});

test("Schmale Ansicht bleibt bedienbar ohne horizontales Scrollen", async t => {
  const page = await session(t, { width: 375, height: 800 });
  await load(page);
  assert.equal(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), true);
  await page.locator("#next").click();
  assert.equal(await page.locator("#form-id").textContent(), "0x0002");
});

function conditionBlock(page, offset) {
  return page.locator(`#entries [data-condition-id="ifr:${offset}"]`);
}

async function openForm(page, id) {
  await page.locator(`[data-form-id="${id}"]`).click();
  assert.equal(await page.locator("#form-id").textContent(), id);
}

test("Dreifache Bedingung, getrennte Ausdrücke und IFR-Geschwisterreihenfolge", async t => {
  const page = await session(t);
  await load(page);
  await openForm(page, "0x0013");
  const outer = conditionBlock(page, "0x33705");
  const children = outer.locator(":scope > .condition-body > .condition-block");
  assert.deepEqual(await children.evaluateAll(items => items.map(item => item.dataset.conditionId)),
    ["ifr:0x33719", "ifr:0x33745"]);
  const gray = children.first().locator(":scope > .condition-body > [data-kind='GRAY_OUT_IF']");
  assert.equal(await gray.getAttribute("data-condition-id"), "ifr:0x3372D");
  assert.equal(await gray.locator(":scope > .condition-header h3").textContent(), "GrayOutIf");
  assert.match(await gray.locator(":scope > .condition-body > [data-statement-id='ifr:0x33739'] h3").textContent(),
    /Port 6 is dedicated to LAN/);
  const expression = outer.locator(":scope > .condition-expression");
  await expression.locator("summary").click();
  assert.deepEqual(await expression.locator("li > code:first-child").allTextContents(),
    ["QUESTION_REF1", "UINT64", "EQUAL"]);
  assert.equal(await expression.locator("article").count(), 0);
});

test("Zwei getrennte DisableIf-Bedingungen behalten ihre Fragen und Nullwerte", async t => {
  const page = await session(t);
  await load(page);
  await openForm(page, "0x0010");
  assert.deepEqual(await page.locator("#entries [data-kind='DISABLE_IF']").evaluateAll(items =>
    items.map(item => item.dataset.conditionId)), ["ifr:0x33278", "ifr:0x332A0"]);
  for (const [offset, id] of [["0x33278", "Q00C3"], ["0x332A0", "Q00C4"]]) {
    const block = conditionBlock(page, offset);
    const question = block.locator(`:scope > .condition-body > [data-statement-id="${id}"]`);
    assert.equal(await block.locator(":scope > .condition-header h3").textContent(), "DisableIf");
    assert.equal(await question.locator(".current-value").textContent(), "Gerätewert nicht erfasst");
    assert.equal(await question.isVisible(), true);
  }
  assert.equal(await page.locator("#entries .structure-issue").count(), 0);
});

test("Die Bedingung eines Formularverweises bleibt im Quellformular", async t => {
  const page = await session(t);
  await load(page);
  const condition = conditionBlock(page, "0x2D16E");
  const link = condition.locator(":scope > .condition-body > [data-statement-id='Q0019']").getByRole("button");
  assert.equal(await link.textContent(), "Zu Formular 0x001F →");
  await link.click();
  assert.equal(await page.locator("#form-id").textContent(), "0x001F");
  assert.equal(await condition.count(), 0);
});

test("Formularübergreifende QUESTION_REF1-Operanden zeigen die tatsächlichen Quellfragen", async t => {
  const page = await session(t);
  await load(page);
  await openForm(page, "0x0013");
  for (const [offset, id] of [["0x33705", "Q0008"], ["0x33719", "Q000C"]]) {
    const expression = conditionBlock(page, offset).locator(":scope > .condition-expression");
    await expression.locator("summary").click();
    assert.match(await expression.locator("li").first().textContent(), new RegExp(`${id} · Formular 0x0001`));
    assert.equal(await expression.locator(".structure-issue").count(), 0);
  }
});

test("Fehlende und widersprüchliche Verweise werden angezeigt und betroffene Karten bleiben erreichbar", async t => {
  const page = await session(t);
  const altered = structuredClone(reference);
  const missing = altered.conditions.find(item => item.node_id === "ifr:0x2D113");
  altered.conditions = altered.conditions.filter(item => item !== missing);
  const referenceBlock = altered.conditions.find(item => item.node_id === "ifr:0x2D16E");
  referenceBlock.body_node_ids = ["ifr:fehlend", "ifr:0x2D1DD"];
  referenceBlock.expression.instructions[0].question_id = "QFFFF";
  const badEnd = altered.ifr_nodes.find(item => item.id === "ifr:0x2D1C9");
  badEnd.end_id = "ifr:0x2D191";
  await load(page, jsonFile(altered));

  assert.match(await page.locator("#entries .structure-issue").allTextContents().then(text => text.join(" ")),
    /Bedingungsreferenz ifr:0x2D113.*Bedingungskörper ifr:0x2D16E.*ifr:fehlend.*Scope ifr:0x2D1C9/s);
  assert.match(await conditionBlock(page, "0x2D16E").locator(".condition-expression").textContent(),
    /Frage QFFFF fehlt/);
  assert.match(await conditionBlock(page, "0x2D16E").textContent(),
    /Kindknoten ifr:fehlend fehlt.*Kindknoten ifr:0x2D1DD hat einen anderen Eltern-Scope/s);
  const fallback = page.locator("#entries .unplaced");
  for (const id of ["Q0018", "Q0019", "Q001A"]) {
    assert.equal(await page.locator(`#entries [data-statement-id="${id}"]`).count(), 1);
    assert.equal(await fallback.locator(`[data-statement-id="${id}"]`).count(), 1);
  }
});

test("Unbekannte Knoten im Körper und im Ausdruck bleiben als Rohdaten zugänglich", async t => {
  const page = await session(t);
  const altered = structuredClone(reference);
  const nodeId = "ifr:0x3372D";
  const condition = altered.conditions.find(item => item.node_id === nodeId);
  condition.expression.encoding = "opaque_ifr";
  condition.expression.instructions = null;
  const operand = altered.ifr_nodes.find(item => item.id === "ifr:0x3372F");
  Object.assign(operand, { kind: "UNKNOWN", opcode: "0xFE", raw_hex: "fe0a0100000000000000" });
  const position = altered.ifr_nodes.findIndex(item => item.id === "ifr:0x33741");
  altered.ifr_nodes.splice(position, 0,
    { id: "ifr:unbekannt", kind: "UNKNOWN", opcode: "0xFF", parent_id: nodeId, raw_hex: "ff02" });
  condition.body_node_ids.push("ifr:unbekannt");

  await load(page, jsonFile(altered));
  await openForm(page, "0x0013");
  const block = conditionBlock(page, "0x3372D");
  await block.locator(":scope > .condition-expression > summary").click();
  assert.match(await block.locator(".condition-expression").textContent(), /Ausdruck nur als IFR-Rohdaten verfügbar/);
  assert.match(await block.locator(".condition-expression [data-node-id='ifr:0x3372F']").textContent(), /fe0a0100/);
  assert.match(await block.locator(":scope > .condition-body > [data-node-id='ifr:unbekannt']").textContent(), /ff02/);
  assert.equal(await block.locator(":scope > .condition-body > [data-statement-id='ifr:0x33739']").count(), 1);
});
