#!/usr/bin/env node
// Host-side bridge. Remote providers are manual-only in V1.
import { readFile, mkdir, writeFile } from 'node:fs/promises';
import { homedir } from 'node:os';
import { join } from 'node:path';
import { randomUUID } from 'node:crypto';
import { pathToFileURL } from 'node:url';

const state = join(process.env.XDG_STATE_HOME || join(homedir(), '.local', 'state'),
    'daimos-devspace-browser-v1');
const catalog = JSON.parse(await readFile(new URL('./providers.json', import.meta.url), 'utf8'));

export function validName(value) {
    if (typeof value !== 'string' || !/^[a-zA-Z0-9_-]{1,64}$/.test(value))
        throw new Error('Invalid profile or job name');
    return value;
}

export function localUrl(value) {
    const url = new URL(value);
    if (!['http:', 'https:'].includes(url.protocol) || url.username || url.password ||
        !['127.0.0.1', '[::1]'].includes(url.hostname))
        throw new Error('V1 browser automation is restricted to literal loopback addresses');
    return url;
}

export function validateAdapter(config) {
    validName(config.name);
    const url = localUrl(config.url);
    if (config.enabled !== true || config.zeroCost !== true)
        throw new Error('Local adapter must explicitly enable zero-cost operation');
    for (const key of ['input', 'submit', 'response', 'complete']) {
        if (typeof config[key] !== 'string' || !config[key].trim())
            throw new Error('Missing selector: ' + key);
    }
    if (!Number.isInteger(config.timeoutMs) || config.timeoutMs < 1000 || config.timeoutMs > 300000)
        throw new Error('Invalid timeout');
    return url;
}

async function privateDir(path) {
    await mkdir(path, { recursive: true, mode: 0o700 });
    return path;
}

async function manualNew(provider, promptFile) {
    if (!Object.hasOwn(catalog, validName(provider)) || catalog[provider].mode !== 'manual')
        throw new Error('Unknown manual provider');
    const prompt = await readFile(promptFile, 'utf8');
    const id = randomUUID();
    const dir = await privateDir(join(state, 'manual', id));
    await writeFile(join(dir, 'prompt.txt'), prompt, { mode: 0o600, flag: 'wx' });
    await writeFile(join(dir, 'job.json'), JSON.stringify({ provider, id }), { mode: 0o600, flag: 'wx' });
    console.log(JSON.stringify({ id, provider, url: catalog[provider].url,
        prompt: join(dir, 'prompt.txt'), reply: join(dir, 'reply.txt') }));
}

async function manualRead(id) {
    console.log(await readFile(join(state, 'manual', validName(id), 'reply.txt'), 'utf8'));
}

async function runLocal(configPath, promptPath) {
    const config = JSON.parse(await readFile(configPath, 'utf8'));
    const url = validateAdapter(config);
    const prompt = await readFile(promptPath, 'utf8');
    const { firefox } = await import('playwright');
    const profile = await privateDir(join(state, 'profiles', config.name));
    const context = await firefox.launchPersistentContext(profile, {
        headless: true, serviceWorkers: 'block', acceptDownloads: false,
        timeout: config.timeoutMs
    });
    try {
        // Filter intercepted page requests by origin. This is not a network
        // sandbox; use only a trusted, locally hosted, zero-cost service.
        // Redirect chains and browser background traffic are not guaranteed
        // to be covered by Playwright routing.
        await context.route('**/*', route => {
            try {
                if (localUrl(route.request().url()).origin === url.origin)
                    return route.continue();
            } catch { /* Deny invalid or external URLs. */ }
            return route.abort();
        });
        await context.routeWebSocket('**/*', ws => ws.close());
        const page = context.pages()[0] || await context.newPage();
        page.setDefaultTimeout(config.timeoutMs);
        await page.goto(url.href, { waitUntil: 'domcontentloaded' });
        if (localUrl(page.url()).origin !== url.origin) throw new Error('Unexpected origin');
        const responses = page.locator(config.response);
        const before = await responses.count();
        await page.locator(config.input).fill(prompt);
        await page.locator(config.submit).click();
        // Adapter contract: each request adds one response element. The
        // completion marker must be a descendant of that new response.
        const response = responses.nth(before);
        await response.locator(config.complete).waitFor({ state: 'visible' });
        const result = await response.innerText();
        if (!result.trim()) throw new Error('Empty response');
        console.log(result);
    } finally { await context.close(); }
}

async function main(args) {
    const [command, ...rest] = args;
    if (command === 'list' && rest.length === 0) {
        console.log(JSON.stringify(catalog, null, 2));
    } else if (command === 'manual-new' && rest.length === 2) {
        await manualNew(...rest);
    } else if (command === 'manual-read' && rest.length === 1) {
        await manualRead(...rest);
    } else if (command === 'run-local' && rest.length === 2) {
        await runLocal(...rest);
    } else {
        throw new Error('Usage: list | manual-new PROVIDER PROMPT | manual-read ID | run-local CONFIG PROMPT');
    }
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
    main(process.argv.slice(2)).catch(error => {
        console.error(error.message);
        process.exitCode = 1;
    });
}
