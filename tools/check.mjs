// ファイルを読むだけで分かる、決まりごとからの外れを見つける。ゲームは要らない。PR のたびに、GitHub の上でも流れる
// 使い方: node tools/check.mjs
// 本体のファイルの一覧は、使わない。公開のリポジトリに置けず、GitHub の上では、本体も見られないため。
// 代わりに、自分のファイルを、本体にない名前のフォルダに置かせて、重なりようがないようにする
import { execFileSync } from 'node:child_process';
import { existsSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

process.chdir(fileURLToPath(new URL('..', import.meta.url)));

// フォルダと、その中のクラスとフォルダの名前に付ける接頭辞
const PROJECTS = { addon: 'SKM', tests: 'SKMT', bench: 'SKMB', demo: 'SKMD' };
// 手で付けた GUID の、そろえてある先頭。これで始まるのに、どこにもないものは、書き間違いとみなす
const OWN_GUID_START = '6B2E8D41A7C35F';
// 下の道具が、一時のコピーに作るリソース。.meta はリポジトリにない
const TEMPORARY_SOURCE = 'tools/config-check.sh';
const TEMPORARY = /\/SKMC_[^/]*$/;
const TEMPORARY_PROJECT = 'config-check';
// GUID で参照される種類。元の画像やワールドの .layer のように、.meta の要らないファイルもあるので、種類を挙げる
const NEEDS_META = /\.(conf|et|bt|ent|layout|edds|xob|emat|acp)$/;
const MUST_BE_TEXT = /\.(c|conf|et|meta|gproj|md|sh|bat|mjs|json|ya?ml|txt)$/;

const errors = [];
const report = (file, line, message) => errors.push(`${file}:${line}: ${message}`);
const lineAt = (text, index) => text.slice(0, index).split('\n').length;

// まだコミットしていないファイルも見る。コミットの前に流して、気づけるようにするため
const files = execFileSync('git', ['ls-files', '-z', '--cached', '--others', '--exclude-standard'], { encoding: 'utf8' })
	.split('\0')
	// 中に別のリポジトリがあると、フォルダの名前だけが返る
	.filter((file) => file && !file.endsWith('/') && existsSync(file));

// Windows PowerShell の > は、UTF-16 で書く。UTF-8 として読むと、中身を見ないまま通してしまう
const decode = (bytes) => {
	const isUtf16 = (bytes[0] === 0xff && bytes[1] === 0xfe) || (bytes[0] === 0xfe && bytes[1] === 0xff);
	return new TextDecoder(isUtf16 ? (bytes[0] === 0xff ? 'utf-16le' : 'utf-16be') : 'utf-8').decode(bytes);
};
const texts = new Map();
for (const file of files) {
	const text = decode(readFileSync(file));
	if (!text.includes('\0'))
		texts.set(file, text);
	else if (MUST_BE_TEXT.test(file))
		report(file, 1, '文字として読めない。UTF-8 で保存する');
}

// 同じパスのファイルは、本体や他の Mod のファイルを上書きする
const projectOf = (file) => Object.keys(PROJECTS).find((project) => file.startsWith(`${project}/`));
for (const file of files) {
	if (file.endsWith('.gproj') && file !== `${projectOf(file)}/addon.gproj`)
		report(file, 1, 'チェックの対象に入っていないプロジェクト。tools/check.mjs の PROJECTS に足す');
}

const resources = [];
for (const file of files) {
	const project = projectOf(file);
	if (!project || file.endsWith('.gproj'))
		continue;

	const tag = PROJECTS[project];
	const inOwnFolder = new RegExp(`^${project}/(scripts/[^/]+|(?!scripts/)[^/]+)/${tag}/`).test(file);
	// プロジェクトの直下には、本体のリソースがないので、重ならない
	const atTop = !file.slice(project.length + 1).includes('/');
	if (!inOwnFolder && !atTop)
		report(file, 1, `本体のファイルを上書きしないように、${project}/<種類>/${tag}/ か ${project}/scripts/Game/${tag}/ の下に置く`);
	if (!file.endsWith('.c'))
		resources.push(file);
}

// GUID から、それを持つファイルを引く
const owners = new Map();
const own = (guid, path, project, file, line) => {
	const other = owners.get(guid);
	if (other && (other.path !== path || other.project !== project))
		report(file, line, `GUID ${guid} が、${other.file} と重なっている`);
	else
		owners.set(guid, { path, project, file });
};

const dependencies = {};
for (const project of Object.keys(PROJECTS)) {
	const file = `${project}/addon.gproj`;
	const text = texts.get(file) ?? '';
	const guid = text.match(/^\s*GUID "([0-9A-F]{16})"/m)?.[1];
	if (!guid) {
		report(file, 1, 'GUID を読めない');
		continue;
	}
	own(guid, '', project, file, 1);
	dependencies[project] = text.match(/Dependencies \{([^}]*)\}/)?.[1].match(/[0-9A-F]{16}/g) ?? [];
}

for (const file of resources) {
	if (!file.endsWith('.meta')) {
		if (NEEDS_META.test(file) && !files.includes(`${file}.meta`))
			report(file, 1, '隣に .meta がない。Workbench で登録するか、既存の .meta を写して作る');
		continue;
	}

	const project = projectOf(file);
	const resource = file.slice(0, -'.meta'.length);
	const path = resource.slice(project.length + 1);
	if (!files.includes(resource))
		report(file, 1, 'この .meta のリソースがない');

	const name = texts.get(file)?.match(/^\s*Name "\{([0-9A-F]{16})\}([^"]*)"/m);
	if (!name) {
		report(file, 1, 'Name の GUID を読めない');
		continue;
	}
	const line = lineAt(texts.get(file), name.index + name[0].indexOf('Name'));
	if (name[2] !== path)
		report(file, line, `Name のパスが、置き場所 (${path}) と違う`);
	own(name[1], path, project, file, line);
}

// .claude/ の文書には、架空のパスと GUID の例がある
const referenceTexts = [...texts].filter(([file]) => !file.startsWith('.claude/') && !file.endsWith('.meta'));
// 引用符の中では、空白などを含む名前も、拡張子まで読む
const REFERENCE = /(?<=["'])\{(?<quotedGuid>[0-9A-Fa-f]{16})\}(?<quotedPath>[^"'\n\\{]*?\.\w+)(?![\w./-])|\{(?<guid>[0-9A-Fa-f]{16})\}(?<path>[\w./-]*[\w-])/g;
const referencesIn = (text) =>
	[...text.matchAll(REFERENCE)].map(({ groups, index }) => ({ guid: groups.quotedGuid ?? groups.guid, path: groups.quotedPath ?? groups.path, index }));
let referenceCount = 0;

for (const { guid, path, index } of referencesIn(texts.get(TEMPORARY_SOURCE) ?? '')) {
	if (TEMPORARY.test(path))
		own(guid, path, TEMPORARY_PROJECT, TEMPORARY_SOURCE, lineAt(texts.get(TEMPORARY_SOURCE), index));
}

const ownPath = new RegExp(`/(${Object.values(PROJECTS).join('|')})/`);
for (const [file, text] of referenceTexts) {
	for (const { guid, path, index } of referencesIn(text)) {
		const owner = owners.get(guid);
		const line = lineAt(text, index);
		if (!owner) {
			if (ownPath.test(path))
				report(file, line, `${path} の GUID が、.meta と合わない: ${guid}`);
			continue;
		}

		referenceCount++;
		if (owner.path !== path)
			report(file, line, `GUID ${guid} は、${path} ではなく ${owner.path || owner.file} のもの`);

		const project = projectOf(file);
		if (project && owner.project === TEMPORARY_PROJECT) {
			report(file, line, `${path} は、${TEMPORARY_SOURCE} が一時のコピーに作るもので、ふだんは読めない`);
			continue;
		}

		// 依存していないプロジェクトのリソースは、そのプロジェクトを入れない起動で読めない
		const target = texts.get(`${owner.project}/addon.gproj`)?.match(/GUID "([0-9A-F]{16})"/)?.[1];
		if (project && project !== owner.project && !dependencies[project]?.includes(target))
			report(file, line, `${project}/ は、${owner.project}/ に依存していないので、${path} を読めない`);
	}

	// パスの付かない GUID (起動のスクリプトの Mod の ID、.gproj の依存) も見る。"{...}" だけのものは、prefab の部品の ID
	for (const { 1: open, 2: guid, 3: close, index } of text.matchAll(/("\{)?\b([0-9A-Fa-f]{16})\b(\}")?/g)) {
		if (open && close)
			continue;

		if (guid.toUpperCase().startsWith(OWN_GUID_START) && !owners.has(guid.toUpperCase()))
			report(file, lineAt(text, index), `GUID ${guid} を持つファイルがない`);
	}
}

// 文字列とコメントの中の class を、宣言と間違えないように、行を保ったまま空白にする
const withoutTexts = (code) =>
	code.replace(/"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])'|\/\/[^\n]*|\/\*[\s\S]*?\*\//g, (part) => part.replace(/[^\n]/g, ' '));
let declarationCount = 0;
for (const [file, text] of texts) {
	const project = projectOf(file);
	if (!project || !file.endsWith('.c'))
		continue;

	const prefix = `${PROJECTS[project]}_`;
	const code = withoutTexts(text);
	const declarations = [
		...code.matchAll(/((?:\b\w+\s+)*)\b(?:class|enum)\s+(\w+)/g),
		...code.matchAll(/()\btypedef\b[^;]*?(\w+)\s*;/g),
	];
	for (const { 0: whole, 1: modifiers, 2: name, index } of declarations) {
		// 本体のクラスの書き換えは、名前を変えられない
		if (/\bmodded\b/.test(modifiers))
			continue;

		declarationCount++;
		if (!name.startsWith(prefix))
			report(file, lineAt(code, index + whole.lastIndexOf(name)), `${name} に、接頭辞 ${prefix} がない`);
	}
}

// 見つけた名前は、出さない。GitHub の上の記録も、公開されるため
const USER_FOLDERS = [
	/(?:[A-Za-z](?::|%3A)|(?<![\w.\/-])(?:\/mnt|\/cygdrive|\/)?\/[A-Za-z])[\\/]+Users[\\/]+([^\\/\s"'`<>|*?)、。]+)/gi,
	/(?:(?<![\w.\/\\-])|(?<=file:\/\/))\/(?:home|Users)\/([^\\/\s"'`<>|*?)、。]+)/g,
	// Claude Code が、プロジェクトの場所から作るフォルダの名前
	/\b[A-Za-z]--Users-([^\\/\s"'`<>|*?)、。-]+)/gi,
];
// runner は、GitHub Actions の実行環境のユーザー
const PLACEHOLDER = /^(\.\.\.|…|[$%{].*|(Public|runner)\.?$)/;
for (const [file, text] of texts) {
	for (const pattern of USER_FOLDERS) {
		for (const { 1: name, index } of text.matchAll(pattern)) {
			if (!PLACEHOLDER.test(name))
				report(file, lineAt(text, index), 'PC のユーザー名を含むパスがある。相対パスか、環境変数か、<名前> の形で書く');
		}
	}
}

for (const error of new Set(errors))
	console.error(error);

const metaCount = resources.filter((file) => file.endsWith('.meta')).length;
console.log(`${files.length} ファイル、.meta ${metaCount}、この Mod のリソースへの参照 ${referenceCount}、宣言 ${declarationCount} を見て、問題 ${errors.length} 件`);

// 探し方が合わなくなって、何も見ていないのに合格になるのを防ぐ
if (!metaCount || !referenceCount || !declarationCount) {
	console.error('見る対象が 1 つも見つからない種類がある。tools/check.mjs の探し方を直す');
	process.exitCode = 1;
}
if (errors.length)
	process.exitCode = 1;
