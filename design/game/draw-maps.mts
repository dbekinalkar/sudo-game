import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';

const mapFile = new URL('MAPS.md', import.meta.url);
const imageFolder = new URL('map-diagrams/', import.meta.url);
const source = readFileSync(mapFile, 'utf8');
const checkOnly = process.argv.includes('--check');
const maps = ['Campus', 'Backbone', 'Switchboard', 'Firewall', 'Outage', 'Partition'];

type Point = [number, number];

function table(section: string, heading: string) {
  const body = section.split('### ' + heading + '\n')[1].trim().split('\n\n')[0];
  return body.split('\n').slice(2).map((line) => line.slice(1, -1).split('|').map((field) => field.trim()));
}

const suits = {
  Compute: ['#ffd9d5', '#a13737', 'C'],
  Storage: ['#d5e9ff', '#20588c', 'S'],
  Network: ['#ffe6a5', '#835a12', 'N'],
  Randomized: ['#eef2f6', '#526478', '?'],
};

const linkStyles = {
  open: 'stroke="#223345" stroke-width="4"',
  closed: 'stroke="#a42e39" stroke-width="5" stroke-dasharray="10 7"',
  disabled: 'stroke="#657486" stroke-width="4" stroke-dasharray="3 8"',
  bypass: 'stroke="#087767" stroke-width="6"',
  backbone: 'stroke="#67449b" stroke-width="4" stroke-dasharray="8 6"',
  barrier: 'stroke="#57402d" stroke-width="7"',
  bridge: 'stroke="#16748a" stroke-width="11"',
};
const regionFills = ['#e4eff2', '#edf4f2', '#dbe9ed'];

function polygon(points: Point[], attributes: string) {
  return `  <polygon points="${points.map(([x, y]) => x + ',' + y).join(' ')}" ${attributes}/>`;
}

function center(points: Point[]): Point {
  let area = 0;
  let x = 0;
  let y = 0;
  for (const [i, [x1, y1]] of points.entries()) {
    const [x2, y2] = points[(i + 1) % points.length];
    const cross = x1 * y2 - x2 * y1;
    area += cross;
    x += (x1 + x2) * cross;
    y += (y1 + y2) * cross;
  }
  return [Math.round(x / (3 * area)), Math.round(y / (3 * area))];
}

function render(name: string, data: string, outageMode: string) {
  const isSwitchboard = name === 'Switchboard';
  const lowOutage = outageMode === 'covered';
  const rows = table(data, 'Nodes');
  const points = name === 'Partition' ? table(data, 'Boundary points') : [];
  const links = table(data, 'Links');
  const backbones = table(data, 'Backbones');
  const regions = table(data, 'Off-grid regions');
  const width = 760;
  const height = ['Campus', 'Backbone'].includes(name) ? 346 : 460;
  const pad = 58;
  const xs = rows.map((row) => Number(row[1]));
  const ys = rows.map((row) => Number(row[2]));
  const plot = (n: number, values: number[], dimension: number) =>
    Math.round(pad + (n - Math.min(...values)) / (Math.max(...values) - Math.min(...values)) * (dimension - 2 * pad));
  const positions = new Map<string, Point>([...rows, ...points].map(([id, x, y]) =>
    [id, [plot(Number(x), xs, width), plot(Number(y), ys, height)]]));
  const point = (id: string) => {
    const position = positions.get(id);
    if (!position) throw new Error(name + ' has no plotted position for ' + id);
    return position;
  };
  const line = (pair: string, attributes: string) => {
    const [a, b] = pair.split('–');
    const [x1, y1] = point(a);
    const [x2, y2] = point(b);
    return `  <line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}" ${attributes} stroke-linecap="round"/>`;
  };
  const label = (x: number, y: number, value: string, style: string) => `  <text x="${x}" y="${y}" class="${style}">${value}</text>`;
  const caption = outageMode ? name + (lowOutage ? ', 1–4 players' : ', 5+ players') : name;
  const example = data.match(/^Diagram example: (.+)\.$/m)?.[1];
  if (lowOutage && !example) throw new Error('Missing Outage diagram example');
  const covered = lowOutage && example ? example.split(', ') : [];
  const overlays = lowOutage ? table(data, 'Overlay sites') : [];
  const disabled = overlays.filter(([, node, , arm]) => covered.includes(node) && arm !== '—')
    .map(([, node, , arm]) => [node, arm].sort().join('–'));
  const diagram = [
    `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${width} ${height}" role="img" aria-labelledby="title desc">`,
    `  <title id="title">${caption} topology</title>`,
    '  <desc id="desc">Node IDs, movement links, backbones and off-grid regions. Exact information and a visual key are in the adjacent map text.</desc>',
    '  <style>',
    '    text { font-family: "DejaVu Sans", sans-serif; text-anchor: middle; dominant-baseline: central; fill: #172835; }',
    '    .node { font-size: 16px; font-weight: bold; }',
    '    .suit { font-size: 11px; font-weight: bold; }',
    '    .region { font-size: 16px; font-weight: bold; paint-order: stroke; stroke: #f7faf9; stroke-width: 5px; stroke-linejoin: round; }',
    '    .note { font-size: 14px; font-weight: bold; fill: #32485d; }',
    '    .hub { font-size: 20px; font-weight: bold; fill: #513781; }',
    '  </style>',
    `  <rect width="${width}" height="${height}" rx="14" fill="#f9fbfc"/>`,
  ];

  const faces = regions.map<[string, Point[]]>(([id, boundary]) => [id, boundary.split(', ').map(point)]);
  for (const [i, [, points]] of faces.entries()) {
    diagram.push(polygon(points, `fill="${regionFills[i % regionFills.length]}"`));
  }

  if (isSwitchboard) {
    const perimeter = data.match(/^Switchboard perimeter: (.+)\.$/m)?.[1];
    if (!perimeter) throw new Error('Missing Switchboard perimeter');
    const connectors = perimeter.split(', ');
    const diamond = connectors.map(point);
    const [x, y] = center(diamond);
    diagram.push(polygon(diamond, 'fill="#eee6fa" stroke="#67449b" stroke-width="5" stroke-linejoin="round"'));
    diagram.push(label(x, y - 12, 'SWITCHBOARD', 'hub'));
    diagram.push(label(x, y + 14, 'Backbones between connectors', 'note'));
  }

  const crossings = [];
  for (const [pair, state] of links) {
    if (state === 'Bridge' || state === 'Barrier') {
      crossings.push([pair, state]);
    } else if (state === 'Closed') {
      diagram.push(line(pair, linkStyles.closed));
    } else if (disabled.includes(pair.split('–').sort().join('–'))) {
      diagram.push(line(pair, linkStyles.disabled));
    } else if (pair.split('–').some((node) => covered.includes(node))) {
      diagram.push(line(pair, linkStyles.bypass));
    } else {
      diagram.push(line(pair, linkStyles.open));
    }
  }

  if (!isSwitchboard) {
    for (const [pair] of backbones) {
      const overlapsLink = links.some(([link]) => link === pair);
      if (overlapsLink) {
        diagram.push(line(pair, 'stroke="#223345" stroke-width="12"'));
        diagram.push(line(pair, 'stroke="#dbcbf3" stroke-width="7"'));
      }
      diagram.push(line(pair, linkStyles.backbone));
    }
  }
  for (const [pair, state] of crossings) {
    diagram.push(line(pair, 'stroke="#f9fbfc" stroke-width="17"'));
    diagram.push(line(pair, state === 'Bridge' ? linkStyles.bridge : linkStyles.barrier));
    if (state === 'Bridge') diagram.push(line(pair, 'stroke="#f4fcff" stroke-width="3"'));
  }

  for (const [id, points] of faces) {
    let [x, y] = center(points);
    if (name === 'Campus' && id === 'F1') x += 100;
    if (name === 'Outage' && id === 'F3' && !lowOutage) y += 24;
    if (name === 'Firewall' && id === 'F7') x -= 28;
    diagram.push(label(x, y, id, 'region'));
  }

  for (const [id, , , printedSuit, , , tags] of rows) {
    const [x, y] = point(id);
    const hub = !lowOutage && tags.match(/(Compute|Storage|Network) Hub/)?.[1];
    if (covered.includes(id)) {
      const color = overlays.find(([, node]) => node === id)?.[0];
      if (!color) throw new Error('Missing overlay for ' + id);
      const attributes = 'fill="#e6f5ee" stroke="#087767" stroke-width="3"';
      if (color.startsWith('Light')) diagram.push(polygon([[x,y-16],[x+14,y+10],[x-14,y+10]], attributes));
      else if (color.startsWith('Dark')) diagram.push(`  <circle cx="${x}" cy="${y}" r="13" ${attributes}/>`);
      else diagram.push(`  <rect x="${x-12}" y="${y-12}" width="24" height="24" rx="3" ${attributes}/>`);
      diagram.push(label(x, y + 1, id, 'suit'));
      continue;
    }
    const suit = hub || (printedSuit === 'Hub or randomized' ? 'Randomized' : printedSuit);
    if (!Object.hasOwn(suits, suit)) throw new Error('Unknown suit ' + suit);
    const [fill, stroke, code] = suits[suit as keyof typeof suits];
    if (hub) {
      diagram.push(`  <rect x="${x - 24}" y="${y - 24}" width="48" height="48" rx="7" fill="${fill}" stroke="${stroke}" stroke-width="3"/>`);
    } else {
      if (tags.includes('Corner')) {
        diagram.push(`  <circle cx="${x}" cy="${y}" r="29" fill="#f9fbfc" stroke="${stroke}" stroke-width="1.5"/>`);
      }
      diagram.push(`  <circle cx="${x}" cy="${y}" r="23" fill="${fill}" stroke="${stroke}" stroke-width="3"/>`);
    }
    diagram.push(label(x, y - 5, id, 'node'));
    diagram.push(label(x, y + 11, code, 'suit'));
    if (hub) diagram.push(label(x, y + 35, hub + ' Hub', 'note'));
    if (tags.includes('Relay')) diagram.push(label(x, y - 35, 'Relay Tower', 'note'));
    if (tags.includes('Shuttle')) diagram.push(label(x, y + 40, 'Shuttle start', 'note'));
  }
  diagram.push('</svg>', '');
  return diagram.join('\n');
}

if (!checkOnly) mkdirSync(imageFolder, { recursive: true });
for (const name of maps) {
  const data = source.split('## ' + name + '\n')[1]?.split(/\n(?=## )/, 1)[0];
  if (!data) throw new Error('Missing map section ' + name);
  const modes = name === 'Outage' ? ['covered', 'hubs'] : [''];
  for (const mode of modes) {
    const filename = name.toLowerCase() + (mode ? '-' + mode : '') + '.svg';
    const file = new URL(filename, imageFolder);
    const content = render(name, data, mode);
    if (checkOnly) {
      if (readFileSync(file, 'utf8') !== content || !data.includes('(map-diagrams/' + filename + ')')) {
        throw new Error(filename + ' needs to be regenerated or linked in MAPS.md');
      }
    } else {
      writeFileSync(file, content);
    }
  }
}
console.log(checkOnly ? 'All seven map diagrams match MAPS.md.' : 'Wrote seven map diagrams.');
