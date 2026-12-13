// Run with Node.js. Pass a directory containing large_en/fr/ru.msgpack.gz
// extracted from the wordfreq 3.1.1 wheel. No dependencies or network at runtime.
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { gunzipSync } from 'node:zlib';

const directory = process.argv[2];
if (!directory) throw new Error('Usage: node tools/update-frequency-words.mjs <wordfreq-data-dir>');

const limit = 5000;
const alphabets = {
    en: /^[a-z]+(?:'[a-z]+)*$/,
    fr: /^[a-zàâäæçéèêëîïôöœùûüÿ]+(?:'[a-zàâäæçéèêëîïôöœùûüÿ]+)*$/,
    ru: /^[а-яё]+$/,
};

function readWords(language) {
    const bytes = gunzipSync(readFileSync(join(directory, `large_${language}.msgpack.gz`)));
    let offset = 0;
    // cBpack v1 is an array containing a header followed by word arrays in
    // decreasing frequency order. Only these MessagePack types are needed.
    function decode() {
        const tag = bytes.readUInt8(offset++);
        if (tag < 0x80) return tag;
        if ((tag & 0xf0) === 0x80) {
            return Object.fromEntries(Array.from({ length: tag & 15 }, () => [decode(), decode()]));
        }
        if ((tag & 0xf0) === 0x90) return Array.from({ length: tag & 15 }, decode);
        if (tag === 0xdc || tag === 0xdd) {
            const size = tag === 0xdc ? 2 : 4;
            const count = bytes.readUIntBE(offset, size);
            offset += size;
            return Array.from({ length: count }, decode);
        }
        let length;
        if ((tag & 0xe0) === 0xa0) length = tag & 31;
        else if (tag === 0xd9 || tag === 0xda || tag === 0xdb) {
            const size = 1 << (tag - 0xd9);
            length = bytes.readUIntBE(offset, size);
            offset += size;
        } else throw new Error(`Unexpected MessagePack tag ${tag}`);
        const start = offset;
        offset += length;
        if (offset > bytes.length) throw new Error('Truncated wordfreq data');
        return bytes.toString('utf8', start, offset);
    }

    const [header, ...bins] = decode();
    if (header.format !== 'cB' || header.version !== 1 || offset !== bytes.length) {
        throw new Error(`Unexpected wordfreq format for ${language}`);
    }
    const words = new Set();
    for (const bin of bins) {
        for (const word of bin) {
            if (word.length >= 3 && word.length <= 64 && alphabets[language].test(word)) words.add(word);
            if (words.size === limit) return [...words];
        }
    }
    throw new Error(`Fewer than ${limit} eligible words for ${language}`);
}

function emitList(dictionary, words) {
    const lines = [];
    for (let start = 0; start < words.length; start += 1000) {
        lines.push(`    AddWords(${dictionary}, LR"(`);
        for (let i = start; i < Math.min(start + 1000, words.length); i += 12) {
            lines.push(words.slice(i, Math.min(i + 12, start + 1000)).join(' '));
        }
        lines.push(')");');
    }
    return lines.join('\n');
}

const latin = [...new Set([...readWords('fr'), ...readWords('en')])];
const russian = readWords('ru');
const output = [
    'namespace {',
    '// Derived data from wordfreq 3.1.1, Copyright 2022 Robyn Speer.',
    '// CC BY-SA 4.0: https://creativecommons.org/licenses/by-sa/4.0/',
    '// Attribution: https://github.com/rspeer/wordfreq/blob/master/NOTICE.md',
    'void AddFrequencyWords(Dictionary& latin, Dictionary& russian) {',
    `    latin.reserve(latin.size() + ${latin.length});`,
    `    russian.reserve(russian.size() + ${russian.length});`,
    emitList('latin', latin),
    emitList('russian', russian),
    '}',
    '}  // namespace',
].join('\n');

const sourceFile = new URL('../fr-ru-switcher.wh.cpp', import.meta.url);
const source = readFileSync(sourceFile, 'utf8');
const block = /(?<=\/\/ BEGIN GENERATED FREQUENCY WORDS\r?\n)[\s\S]*?(?=\/\/ END GENERATED FREQUENCY WORDS)/;
if (!block.test(source)) throw new Error('Generated frequency block missing');
const newline = source.includes('\r\n') ? '\r\n' : '\n';
writeFileSync(sourceFile, source.replace(block, () => output.replaceAll('\n', newline) + newline));
console.log(`Embedded ${latin.length} FR/EN and ${russian.length} RU frequency entries`);
