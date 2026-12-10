// Optional browser smoke test: install Playwright, then run
// CHROMIUM_BIN=/path/to/chromium node tests/offline-smoke.cjs
const assert = require("node:assert/strict");
const { chromium } = require("playwright");
const { pathToFileURL } = require("node:url");
const path = require("node:path");

(async () => {
  const browser = await chromium.launch({
    executablePath: process.env.CHROMIUM_BIN || undefined,
    args: process.env.CHROMIUM_NO_SANDBOX === "1" || process.getuid?.() === 0 ? ["--no-sandbox"] : [],
  });
  try {
    const ctx = await browser.newContext({
      viewport: { width: 375, height: 812 },
      offline: true,
      isMobile: true,
      hasTouch: true,
    });
    const page = await ctx.newPage();
    const errors = [];
    const outgoing = [];
    page.on("pageerror", (error) => errors.push(error.message));
    page.on("request", (request) => {
      if (/^https?:/.test(request.url())) outgoing.push(request.url());
    });
    await page.goto(pathToFileURL(path.resolve(__dirname, "../Play Halloweekend.html")).href);
    await page.getByLabel("SURVIVOR NAME").fill("Maple");
    await page.getByRole("button", { name: /Create a room/ }).click();
    await page.getByRole("button", { name: /Open Survivor 2/ }).click();
    const code = await page.getByLabel("ROOM CODE").inputValue();
    assert.match(code, /^[A-Z2-9]{6}$/);
    await page.getByLabel("SURVIVOR NAME").fill("Moth");
    await page.getByRole("button", { name: /Join the survivors/ }).click();
    await page.getByRole("button", {name:/Back to Survivor 1/}).click();
    await page.getByRole("button", { name: /Begin the lockdown/ }).click();
    await page.getByRole("button", { name: /Enter the night/ }).click();
    await page.getByRole("button", { name: /End turn/ }).click();
    await page.getByRole("button", { name: /Switch to Survivor 2/ }).click();
    await page.getByRole("button", { name: /Enter the night/ }).click();
    await page.getByRole("button", { name: /End turn/ }).click();
    await page.getByRole("button", { name: /Switch to Survivor 1/ }).click();
    await page.getByRole("button", { name: /Enter the night/ }).click();
    await page.locator(".clock b").filter({ hasText: /39\s*ROUNDS LEFT/ }).waitFor();
    await page.reload();
    await page.getByRole("button", { name: /Enter the night/ }).click();
    await page.locator(".clock b").filter({ hasText: /39\s*ROUNDS LEFT/ }).waitFor();
    assert.deepEqual(errors, []);
    assert.deepEqual(outgoing, []);
    console.log("file:// Chromium, 375px, offline: create/join, start, two turns, refresh recovery, no page errors, no HTTP requests");
  } finally {
    await browser.close();
  }
})().catch((error) => { console.error(error); process.exitCode = 1; });
