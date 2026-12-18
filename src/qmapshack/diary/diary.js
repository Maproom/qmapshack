'use strict';
// Shows the project data built by CDiaryData. All values arrive formatted and translated.

const kFirstItems = 24;

let data = null;
let isPrinting = false;
// what the user opened or closed, kept when new data arrives
const ui = { opened: new Set(), showAll: new Set(), filter: '', groups: new Set() };
// the parts of the page to show, see CDetailsPrj
let parts = new Set();
// the maps behind the pictures by item key, and which of them are up to date
const tiles = { maps: new Map(), fresh: new Map() };
// the formatted texts of the page being drawn, see texts()
let contents = [];
// the keys of the items in the lists being drawn, also of those not shown yet
let listed = [];
// the margins of the page in CSS pixels from the edges of the window, see setMargins()
const kDefaultMargin = 20;
const margins = { left: kDefaultMargin, right: kDefaultMargin };
const kMarginStep = 10;
// the text keeps this width while a margin is dragged
const kMinTextWidth = 200;

const esc = (s) => String(s).replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`);

// the web view blocks links to local files, QMapShack opens them
const linkTo = (uri) => (/^\s*file:/i.test(uri) ? `qms:open?url=${encodeURIComponent(uri.trim())}` : uri);

const kTags = new Set(['A', 'B', 'BIG', 'BLOCKQUOTE', 'BR', 'CAPTION', 'CENTER', 'CODE', 'DD', 'DEL', 'DIV', 'DL', 'DT', 'EM',
  'FONT', 'H1', 'H2', 'H3', 'H4', 'H5', 'H6', 'HR', 'I', 'IMG', 'INS', 'LI', 'OL', 'P', 'PRE', 'S', 'SMALL', 'SPAN', 'STRIKE',
  'STRONG', 'SUB', 'SUP', 'TABLE', 'TBODY', 'TD', 'TFOOT', 'TH', 'THEAD', 'TR', 'TT', 'U', 'UL']);
const kDropped = new Set(['HEAD', 'IFRAME', 'MATH', 'NOSCRIPT', 'OBJECT', 'SCRIPT', 'STYLE', 'SVG', 'TEMPLATE', 'TITLE']);
const kStyles = ['color', 'background-color', 'font-weight', 'font-style', 'text-decoration', 'vertical-align',
  'text-align', 'font-size', 'font-family', 'list-style-type'];
const kAttributes = ['align', 'bgcolor', 'border', 'cellpadding', 'cellspacing', 'color', 'colspan', 'dir', 'face', 'height',
  'rowspan', 'size', 'start', 'type', 'valign', 'width'];

/** A template neither loads nor runs anything */
function parse(html) {
  const template = document.createElement('template');
  // the fields of a form would hide its properties
  template.innerHTML = html.replace(/<(\/?)form\b/gi, '<$1div');
  return template.content;
}

/** The text of an item reduced to plain formatting, links and embedded pictures; null if there is no text */
function rich(html) {
  const isVisible = (color) => color && !/^(transparent|initial|inherit|unset|revert|rgba\(.*, 0\))/.test(color);
  // hasColor: the text brings its own colour
  const copy = (from, to, hasColor) => {
    for (const node of from.childNodes) {
      if (node.nodeType === Node.TEXT_NODE) {
        to.append(node.data);
        continue;
      }
      const tag = node.nodeType === Node.ELEMENT_NODE ? node.tagName.toUpperCase() : '';
      if (!tag || kDropped.has(tag)) {
        continue;
      }
      if (!kTags.has(tag)) {
        copy(node, to, hasColor);
        continue;
      }
      const element = document.createElement(tag);
      for (const name of kStyles) {
        const value = node.style.getPropertyValue(name);
        if (value) {
          element.style.setProperty(name, value);
        }
      }
      for (const name of kAttributes.filter((name) => node.hasAttribute(name))) {
        element.setAttribute(name, node.getAttribute(name));
      }
      if (tag === 'A') {
        const href = (node.getAttribute('href') || '').trim();
        if (/^(https?|mailto|file|geo):/i.test(href)) {
          element.setAttribute('href', linkTo(href));
          element.title = href;
        }
      } else if (tag === 'IMG') {
        const src = node.getAttribute('src') || '';
        if (!/^data:image\//i.test(src)) {
          continue;
        }
        element.setAttribute('src', src);
      }
      const isColored = hasColor || Boolean(element.style.color || element.getAttribute('color'));
      if (!isColored && (isVisible(element.style.backgroundColor) || element.hasAttribute('bgcolor'))) {
        // written for black text, which is not the colour of a dark theme
        element.style.color = '#000';
      }
      copy(node, element, isColored);
      to.append(element);
    }
  };
  const target = document.createElement('div');
  copy(parse(html), target, false);
  target.dir = 'auto';
  // by the text editor of QMapShack
  target.className = /<meta name="qrichtext"/.test(html) ? 'rich spaces' : 'rich';
  return target.textContent.trim() || target.querySelector('img[src]') ? target : null;
}

function plain(html) {
  const source = parse(html);
  source.querySelectorAll('style, script, title').forEach((element) => element.remove());
  source.querySelectorAll('br, p, div, dt, dd, li, tr, td, th, h1, h2, h3, h4, h5, h6').forEach((element) => element.after(' '));
  return source.textContent.replace(/\s+/g, ' ').trim();
}

const icon = (name, title = '') => `<img alt="${esc(title)}" title="${esc(title)}" src="${data.icons[name]}">`;
const counted = ([one, many], n) => (n === 1 ? one : many.replace('%1', n));
const value = ([val, unit]) => esc(unit ? `${val} ${unit}` : val);
const big = ([val, unit]) => `${esc(val)}<small>${unit ? ` ${esc(unit)}` : ''}</small>`;

/** A link to edit a part of an item, or of the project as it has no key; see CDetailsPrj::slotLinkActivated() */
function edit(item, what, title, text) {
  if (!data.editable || !item.editable) {
    return '';
  }
  const href = `qms:${what}${item.key === undefined ? '' : `?key=${encodeURIComponent(item.key)}`}`;
  return text ? `<a class="add" href="${href}">${esc(text)}</a>`
    : `<a class="edit" href="${href}" title="${esc(title)}" aria-label="${esc(`${title}: ${item.name}`)}">${icon('://icons/Editable.svgt')}</a>`;
}

/** A formatted text is added by draw(): as HTML inside of a table it could end it
    @param text  HTML or the result of rich() */
const textBlock = (head, text) => `<div class="text"><h3>${head}</h3>${
  typeof text === 'string' ? `<div>${text}</div>` : `<div data-content="${contents.push(text) - 1}"></div>`}</div>`;

/** @param isEditable  with links to edit each of the texts */
function texts(item, isEditable) {
  const tr = data.tr;
  const isSafe = ([uri]) => uri.trim() && !/^\s*(javascript|data|vbscript|qms|qrc):/i.test(uri);
  const links = item.links.filter(([, text]) => text).map(([uri, text]) => !isSafe([uri]) ? `<span dir="auto">${esc(text)}</span>` :
    `<a href="${esc(linkTo(uri))}" title="${esc(uri)}" dir="auto">${esc(text)}</a>`).join('<br>');
  const kinds = [['description', tr.description, item.desc && rich(item.desc), tr.editDescription, tr.addDescription],
    ['comment', tr.comment, item.cmt && rich(item.cmt), tr.editComment, tr.addComment],
    ['links', tr.links, links, tr.editLinks, tr.addLinks]];
  let html = '';
  let missing = '';
  for (const [what, label, text, title, add] of kinds) {
    if (text) {
      html += textBlock(esc(label) + (isEditable ? edit(item, what, title) : ''), text);
    } else if (isEditable && (what !== 'comment' || item.cmt !== undefined)) {
      missing += edit(item, what, title, add);
    }
  }
  return html + (missing ? `<div class="missing">${missing}</div>` : '');
}

function activities(acts, names) {
  if (!acts) {
    return '';
  }
  const head = data.actColumns.map((c) => `<th>${esc(c)}</th>`).join('');
  const rows = acts.map((a) => {
    const first = a.total ? esc(data.tr.total)
      : `<i style="background:${esc(a.color)}"></i>${icon(a.icon, names ? '' : a.name)}${names ? `<span>${esc(a.name)}</span>` : ''}`;
    return `<tr${a.total ? ' class="total"' : ''}><td>${first}</td>${
      a.values.map((v) => `<td>${value(v)}</td>`).join('')}</tr>`;
  });
  return `<div class="scroll"><table class="acts"><tr><th></th>${head}</tr>${rows.join('')}</table></div>`;
}

/** @return a function for the y of an elevation in the profile */
function profileY(eles, height) {
  const min = Math.min(...eles);
  const range = Math.max(...eles) - min || 1;
  return (ele) => height - 2 - (ele - min) / range * (height - 5);
}

// [px] the line of the activities on the x axis, kActivityLineHeight in CPlotRenderer.cpp
const kActivityLine = 6;

/** The colour of an activity on screen or on paper */
const activityStyle = (property, screen, paper) => ` style="${property}:${esc(isPrinting ? paper : screen)}"`;

/** @param ranges  the activities along the track, see CDiaryData::activityRanges()
    @param isLine  the activities as a line on the x axis, else each fills its part of the area */
function profile(trk, height, mark, ranges = [], isLine = false) {
  const eles = trk.profile;
  const last = eles.length - 1;
  const y = profileY(eles, height);
  const x = (i) => (i / last * 100).toFixed(1);
  // between two elevations
  const eleAt = (i) => eles[Math.floor(i)] + (i % 1) * (eles[Math.ceil(i)] - eles[Math.floor(i)]);
  const point = (i, ele) => `${x(i)} ${y(ele).toFixed(1)}`;
  const line = eles.map((ele, i) => point(i, ele));
  const span = ({ from, to }) => [from, to].map((part) => Math.min(Math.max(part, 0), 1) * last);
  const area = (a, b, kind = '', style = '', name = '') => {
    const top = [point(a, eleAt(a)), ...line.slice(Math.floor(a) + 1, Math.ceil(b)), point(b, eleAt(b))];
    return `<path class="area${kind}"${style} d="M${x(a)} ${height}L${top.join('L')}L${x(b)} ${height}Z">${
      name ? `<title>${esc(name)}</title>` : ''}</path>`;
  };
  const areas = isLine || !ranges.length ? [area(0, last)] : ranges.map((range) => {
    const [a, b] = span(range);
    return range.fill ? area(a, b, '', activityStyle('fill', range.fill, range.paperFill), range.name)
      : area(a, b, ' noActivity', '', range.name);
  });
  // a band along the x axis and, where an activity starts, a line up to the profile
  const lines = !isLine ? [] : ranges.filter((range) => range.line).map((range) => {
    const [a, b] = span(range);
    const start = a > 0 ? `<path class="start"${activityStyle('stroke', range.line, range.paperLine)} d="M${x(a)} ${height}V${y(eleAt(a)).toFixed(1)}"/>` : '';
    return `<rect${activityStyle('fill', range.line, range.paperLine)} x="${x(a)}" y="${height - kActivityLine}" width="${(x(b) - x(a)).toFixed(1)}" height="${
      kActivityLine}"><title>${esc(range.name)}</title></rect>${start}`;
  });
  return `<svg class="profile" viewBox="0 0 100 ${height}" preserveAspectRatio="none" style="height:${height}px">` +
    `${areas.join('')}<path class="line" d="M${line.join('L')}"/>${lines.join('')}` +
    (mark === undefined ? '</svg>' : `<path class="mark" d="M${mark * 100} 0V${height}"/></svg>`);
}

/** The icons of the activities above their line, each in the middle of its part; diary.css hides one too wide for it
    @param top  [px] of the profile */
function activityIcons(ranges, top, height) {
  return ranges.filter((range) => range.icon).map((range) => {
    const left = Math.min(Math.max(range.from, 0), 1) * 100;
    const width = Math.min(Math.max(range.to, 0), 1) * 100 - left;
    return `<div class="actIcon" style="left:${left}%;width:${width}%;top:${top + height - kActivityLine - 1}px">` +
      `${icon(range.icon, range.name)}</div>`;
  }).join('');
}

/** A waypoint at the track has its own entry, a described track point has not */
const stopItem = (stop) => data.byKey.get(stop.wpt) || stop;

/** The number of a track point or the letter of a waypoint, the same each time the track passes it */
const stopLabel = (stop) => `<span class="label${stop.wpt ? '' : ' number'}">${esc(stop.label)}</span>`;

/** The profile with the symbols of the stops above it */
function stopProfile(trk) {
  // the letters are explained in the list of the stops only
  const hasLetters = (parts.has('tracks.waypoints') || parts.has('tracks.roadbook')) && trk.stops.some(({ wpt }) => wpt);
  const letterHeight = hasLetters ? 16 : 0;
  const rowHeight = 18 + letterHeight;
  const height = 62;
  const profileTop = profileY(trk.profile, height);
  const lastInRow = [];
  const marks = trk.stops.map((stop) => {
    const x = stop.part * 100;
    let row = lastInRow.findIndex((last) => x - last >= 3);
    if (row < 0) {
      row = Math.min(lastInRow.length, 4);
    }
    lastInRow[row] = x;
    return { stop, x, row };
  });
  const top = lastInRow.length * rowHeight;
  let html = '';
  for (const { stop, x, row } of marks) {
    const ele = trk.profile[Math.round(stop.part * (trk.profile.length - 1))];
    const y = top + profileTop(ele);
    const start = (row + 1) * rowHeight - 2;
    const name = esc(`${stopItem(stop).name}, ${stop.distance.join(' ')}`);
    const symbolTop = row * rowHeight + letterHeight;
    html += `<i style="left:${x}%;top:${start}px;height:${Math.max(0, y - start)}px"></i>`;
    if (stop.wpt) {
      html += `<img alt="${name}" title="${name}" src="${data.icons[stopItem(stop).icon]}" style="left:${x}%;top:${symbolTop}px">`;
    }
    if (hasLetters || !stop.wpt) {
      html += `<div title="${name}" style="left:${x}%;top:${stop.wpt ? row * rowHeight : symbolTop}px">${stopLabel(stop)}</div>`;
    }
  }
  const isNone = parts.has('tracks.profile.none');
  const isLine = !isNone && parts.has('tracks.profile.line');
  const ranges = isNone ? [] : trk.ranges;
  return `<div class="stops" style="padding-top:${top}px">${profile(trk, height, undefined, ranges, isLine)}${
    isLine ? activityIcons(ranges, top, height) : ''}${html}</div>`;
}

/** Changes with the line or the stops of an item */
const geometry = (item) => (item.geometry ??= JSON.stringify([item.shape, (item.stops || []).map((stop) => stop.pos)]));

/** The line of an item, on its map with the symbols of its waypoints, or small with a mark at one of them */
function tile(item, mark) {
  const cached = mark ? null : tiles.maps.get(item.key);
  const map = cached && cached.image && cached.geometry === geometry(item) ? cached : null;
  const { image, shape } = map || item;
  const d = `M${shape.join(' ')}${item.area ? 'Z' : 'h.01'}`;
  const line = shape.length ? `${map ? `<path class="halo" d="${d}"/>` : ''}<path class="line" d="${d}"/>` : '';
  const circle = mark ? `<circle cx="${mark.pos[0]}" cy="${mark.pos[1]}" r="7"/>` : '';
  const symbols = mark || !item.stops ? '' : item.stops.map((stop, i) => {
    if (!stop.wpt) {
      return '';
    }
    const [x, y] = map ? map.stops[i] : stop.pos;
    return `<img alt="" title="${esc(stopItem(stop).name)}" src="${
      data.icons[stopItem(stop).icon]}" style="left:${x}%;top:${y}%">`;
  }).join('');
  return `<div class="tile${item.area ? ' filled' : ''}${map ? ' mapped' : ''}"${
    mark || !shape.length ? '' : ` data-tile="${esc(item.key)}"`}>${
    map ? `<img class="map" alt="" src="${image}">` : ''}<svg viewBox="0 0 100 100">${line}${circle}</svg>${symbols}</div>`;
}

/** Called by CDiaryView: the items in or near the view, or all to print, without an up-to-date map */
function visibleTiles() {
  if (!data) {
    return [];
  }
  const kNear = 200;
  const keys = new Set();
  for (const element of document.querySelectorAll('[data-tile]')) {
    const { top, bottom } = element.getBoundingClientRect();
    const item = data.byKey.get(element.dataset.tile);
    const isNear = bottom > -kNear && top < window.innerHeight + kNear;
    if ((isPrinting || isNear) && tiles.fresh.get(item.key) !== geometry(item)) {
      keys.add(item.key);
    }
  }
  return [...keys];
}

/** Called by CDiaryView */
function setTile(key, map) {
  const item = data.byKey.get(key);
  // the item may have changed since the last data
  if (!item || !item.shape || (map.image && map.stops.length !== (item.stops || []).length)) {
    return;
  }
  tiles.maps.set(key, { ...map, geometry: geometry(item) });
  tiles.fresh.set(key, geometry(item));
  for (const element of document.querySelectorAll(`[data-tile="${CSS.escape(key)}"]`)) {
    element.outerHTML = tile(item);
  }
}

/** Called by CDiaryView */
function refreshTiles() {
  tiles.fresh.clear();
}

/** Called by CDiaryView: shows complete lists, the icons and the layout for paper, see .paper in diary.css */
function setPrinting(on) {
  isPrinting = on;
  document.documentElement.classList.toggle('paper', on);
  document.documentElement.classList.remove('pageless');
  document.body.style.width = '';
  if (data) {
    data.icons = on ? { ...data.screenIcons, ...data.paperIcons } : data.screenIcons;
    draw();
  }
}

/** Called by CDiaryView while printing: the height of the page laid out @p width CSS pixels wide, for a PDF without
    page breaks */
function layoutPageless(width) {
  document.documentElement.classList.add('pageless');
  document.body.style.width = `${width}px`;
  return Math.ceil(document.body.getBoundingClientRect().height);
}

/** What only a geocache has */
function geocache({ descs, hint, attributes }) {
  const desc = document.createElement('div');
  desc.append(...descs.map(rich).filter(Boolean));
  return [[data.tr.cacheDescription, desc.hasChildNodes() && desc], [data.tr.hint, rich(hint)], [data.tr.attributes, esc(attributes)]]
    .map(([label, text]) => (text ? textBlock(esc(label), text) : '')).join('');
}

function body(type, item) {
  let html = (item.warnings || []).map((w) => `<span class="warn">${esc(w)}</span>`).join('');
  if (item.profile && item.profile.length) {
    html += `${stopProfile(item)}<div class="axis">${item.axis.map((a) => `<span>${esc(a)}</span>`).join('')}</div>`;
  }
  const acts = parts.has('tracks.activities') ? activities(item.acts, false) : '';
  html += acts;
  if (item.photo) {
    html += `<img class="photo" alt="" src="${item.photo}">`;
  }
  // the table has the sums, too
  const facts = parts.has(`${type}.facts`) ? [...(acts ? [] : item.sums || []), ...item.facts] : [];
  if (facts.length) {
    html += `<div class="facts">${facts.map(([label, text, wide]) =>
      `<div${wide ? ' class="wide"' : ''}><h3>${esc(label)}</h3>${esc(text)}</div>`).join('')}</div>`;
  }
  if (parts.has(`${type}.texts`)) {
    html += texts(item, true);
  }
  if (item.geocache && parts.has('waypoints.geocache')) {
    html += geocache(item.geocache);
  }
  return item.shape ? `<div class="body">${tile(item)}<div>${html}</div></div>${along(item)}` : `<div class="body plain">${html}</div>`;
}

/** Letter or number, symbol, name and basic data of a stop, with more html below */
function stopEntry(stop, times, more) {
  const item = stopItem(stop);
  const sub = [item.elevation ? item.elevation.join(' ') : '', ...times].filter(Boolean).join(' · ');
  // of a geocache the basics only
  const cache = item.geocache ? `<div>${esc(item.geocache.summary)}</div>` : '';
  return `<div class="stop">${stopLabel(stop)}<div>${stop.wpt ? icon(item.icon) : ''}<b dir="auto">${esc(item.name)}</b>${
    edit(item, 'edit', data.tr.editDetails)}<div class="sub">${esc(sub)}</div>${cache}${more}</div></div>`;
}

/** @return the texts and the photo of a stop; of a geocache the basics only */
function stopAbout(stop) {
  const item = stopItem(stop);
  if (!stop.wpt || item.geocache) {
    return ['', ''];
  }
  return [texts(item, false), item.photo ? `<img class="photo" alt="" src="${item.photo}">` : ''];
}

/** The stops along the track in columns, each waypoint once. The roadbook has them, too. */
function along(trk) {
  if (!trk.stops || !trk.stops.length || !parts.has('tracks.waypoints') || parts.has('tracks.roadbook')) {
    return '';
  }
  const passes = [...Map.groupBy(trk.stops, (stop) => stop.wpt || stop).values()];
  return `<div class="along">${passes.map((stops) =>
    stopEntry(stops[0], stops.map(({ time }) => time), stopAbout(stops[0]).join(''))).join('')}</div>`;
}

/** The table of the stops along the track */
function roadbook(trk) {
  if (!parts.has('tracks.roadbook') || !trk.stops || !trk.stops.length) {
    return '';
  }
  const rows = trk.stops.map((stop) => {
    const [about, photo] = stopAbout(stop);
    const legs = stop.legs.map(([length, climb]) => `<td>${esc(length)}<div class="sub">${esc(climb)}</div></td>`);
    const where = `<td><div class="where">${trk.profile.length ? profile(trk, 42, stop.part) : ''}${tile(trk, stop)}</div></td>`;
    const below = about || photo ? `<tr class="about"><td colspan="5"><div><div>${about}</div>${photo}</div></td></tr>` : '';
    return `<tbody><tr><td>${stopEntry(stop, [stop.time], '')}</td>${
      legs.join('')}${where}</tr>${below}</tbody>`;
  });
  const head = [data.tr.waypoint, ...data.tr.legs, ''];
  return `<div class="roadbook scroll"><table><thead><tr>${head.map((h) => `<th>${esc(h)}</th>`).join('')}</tr></thead>${
    rows.join('')}</table></div>`;
}

function entry(type, item) {
  const open = ui.opened.has(item.key);
  const note = open ? '' : item.geocache?.summary || plain(item.desc || item.cmt);
  const sub = [item.date, item.group, note].filter(Boolean).join(' · ');
  const small = !open && item.profile && item.profile.length ? profile(item, 26) : '';
  // with a tooltip
  const labeled = (label, html) => `<span title="${esc(data.tr[label])}">${html}</span>`;
  const values = type === 'waypoints'
    ? `<span class="val">${item.elevation ? labeled('elevation', value(item.elevation)) : ''}</span>`
    : `<span class="opt">${small}</span>` +
      `<span class="val main">${item.area ? labeled('area', big(item.area)) : labeled('distance', big(item.distance))}</span>` +
      `<span class="val">${item.ascent ? `${labeled('ascent', `↗ ${value(item.ascent)}`)}<br>${
        labeled('descent', `↘ ${value(item.descent)}`)}` : ''}</span>` +
      `<span class="val time">${
        item.time ? labeled(type === 'routes' ? 'timeEstimated' : 'timeMoving', value(item.time)) : ''}</span>`;
  return `<div class="item"><div class="head"><button class="row ${type}" data-key="${esc(item.key)}" aria-expanded="${open}">${
    icon(item.icon)}<span><div class="name" dir="auto">${esc(item.name)}</div><div class="sub">${esc(sub)}</div></span>${
    values}</button>${edit(item, 'edit', data.tr.editDetails)}</div>${open ? body(type, item) : ''}${roadbook(item)}</div>`;
}

/** @return true if the item has the text of the filter */
function matches(item) {
  if (!ui.filter) {
    return true;
  }
  item.search ??= [item.name, item.group, item.date, plain(item.desc), plain(item.cmt), ...item.facts.map((f) => f[1]),
    ...item.links.map((l) => l[1])].join('\n').toLowerCase();
  return item.search.includes(ui.filter);
}

/** One button for each symbol of the waypoints, the most frequent first */
function groups(waypoints) {
  // all of them: a click must not change the order
  const counts = new Map(data.waypoints.map((wpt) => [wpt.group, 0]));
  for (const wpt of waypoints) {
    counts.set(wpt.group, counts.get(wpt.group) + 1);
  }
  const shown = [...counts].filter(([group, n]) => n || ui.groups.has(group));
  if (shown.length < 2 && !ui.groups.size) {
    return '';
  }
  return `<div class="groups">${shown.sort((a, b) => b[1] - a[1]).map(([group, n]) =>
    `<button data-group="${esc(group)}" aria-pressed="${ui.groups.has(group)}">${icon(`wpt/${group}`)}<b>${n}</b> ${
      esc(group)}</button>`).join('')}</div>`;
}

function section(type) {
  if (!parts.has(type)) {
    return '';
  }
  let items = data[type].filter(matches);
  const buttons = type === 'waypoints' ? groups(items) : '';
  if (type === 'waypoints' && ui.groups.size) {
    items = items.filter((wpt) => ui.groups.has(wpt.group));
  }
  listed.push(...items.map((item) => item.key));
  if (!items.length && !buttons) {
    return '';
  }
  const shown = isPrinting || ui.showAll.has(type) ? items : items.slice(0, kFirstItems);
  const more = shown.length === items.length ? ''
    : `<button class="more" data-more="${type}">${esc(data.tr.showAll.replace('%1', items.length))}</button>`;
  return `<section><h2>${esc(counted(data.tr[type], items.length))}</h2>${buttons}<div class="list">${
    shown.map((item) => entry(type, item)).join('')}</div>${more}</section>`;
}

function draw() {
  if (!data) {
    return;
  }
  const y = window.scrollY;
  const active = document.activeElement;
  const focused = ['data-key', 'data-group', 'data-margin', 'href'].filter((name) => active?.hasAttribute(name))
    .map((name) => `[${name}="${CSS.escape(active.getAttribute(name))}"]`)[0];
  // a waypoint can be in the tables of several tracks
  const index = focused ? [...document.querySelectorAll(focused)].indexOf(active) : 0;
  contents = [];
  listed = [];
  const sums = !data.tracks.length || !parts.has('totals') ? '' : `<div class="sums">${data.sums.map(([label, v]) =>
    `<div><b>${big(v)}</b><span>${esc(label)}</span></div>`).join('')}</div>`;
  const acts = data.tracks.length && parts.has('activities') ? activities(data.acts, true) : '';
  const head = ui.filter ? '' : `<h1 dir="auto">${esc(data.name)}${edit(data, 'name', data.tr.editName)}</h1><p class="sub">${
    esc([data.time, data.keywords || data.tr.noKeywords].filter(Boolean).join(' · '))}${edit(data, 'keywords', data.tr.editKeywords)}</p>${
    texts(data, true)}${sums}${acts}`;
  const lists = ['tracks', 'waypoints', 'routes', 'areas'].map(section).join('');
  document.body.innerHTML = head + (lists || (ui.filter ? `<p>${esc(data.tr.noMatch)}</p>` : ''));
  document.body.prepend(ruler);
  for (const stop of ruler.children) {
    stop.title = data.tr.margins[stop.dataset.margin];
    stop.setAttribute('aria-label', stop.title);
  }
  for (const element of document.querySelectorAll('[data-content]')) {
    element.replaceWith(contents[element.dataset.content]);
  }
  contents = [];
  window.scrollTo(0, y);
  if (focused) {
    const same = document.querySelectorAll(focused);
    (same[index] || same[0])?.focus({ preventScroll: true });
  }
  // CDiaryView reads this: the Qt::CheckState of "Details"
  const opened = listed.filter((key) => ui.opened.has(key)).length;
  console.info(`expanded:${!opened ? 0 : opened < listed.length ? 1 : 2}`);
}

document.addEventListener('click', (event) => {
  const button = event.target.closest('button');
  if (!button) {
    return;
  }
  const { key, group, more } = button.dataset;
  if (more !== undefined) {
    ui.showAll.add(more);
  } else if (group !== undefined) {
    if (!ui.groups.delete(group)) {
      ui.groups.add(group);
    }
    // a shorter list must not move the buttons
    document.body.style.minHeight = `${window.scrollY + window.innerHeight}px`;
  } else if (!ui.opened.delete(key)) {
    ui.opened.add(key);
  }
  draw();
  if (more !== undefined) {
    document.querySelectorAll(`.row.${more}`)[kFirstItems]?.focus({ preventScroll: true });
  }
});

// the space below a shorter list goes when it is scrolled out of view
document.addEventListener('scroll', () => {
  const { style } = document.body;
  if (style.minHeight) {
    style.minHeight = `${Math.min(parseFloat(style.minHeight), window.scrollY + window.innerHeight)}px`;
  }
});

/** Shows the margins as set; resets them if they leave no room for the text, as a stop would be outside the window or
    behind the other one */
function applyMargins() {
  const width = document.documentElement.clientWidth;
  // a hidden page may not have its width yet
  if (document.visibilityState === 'visible' && width > 0 && margins.left + margins.right >= width) {
    margins.left = kDefaultMargin;
    margins.right = kDefaultMargin;
    reportMargins();
  }
  for (const side of ['left', 'right']) {
    document.documentElement.style.setProperty(`--margin-${side}`, `${margins[side]}px`);
    ruler.querySelector(`[data-margin=${side}]`).setAttribute('aria-valuenow', margins[side]);
  }
}

/** Moves a margin stop to a value in CSS pixels, in steps */
function moveMargin(side, value) {
  const other = side === 'left' ? 'right' : 'left';
  const max = Math.max(0, document.documentElement.clientWidth - kMinTextWidth - margins[other]);
  margins[side] = Math.min(max, Math.max(0, Math.round(value / kMarginStep) * kMarginStep));
  applyMargins();
}

// CDiaryView stores the margins
const reportMargins = () => console.info(`margins:${margins.left},${margins.right}`);

/** The ruler above the page, with a stop for each margin like a typewriter */
const ruler = document.createElement('div');
ruler.className = 'ruler';
for (const side of ['left', 'right']) {
  const stop = document.createElement('div');
  stop.className = 'marginStop';
  stop.dataset.margin = side;
  stop.tabIndex = 0;
  stop.setAttribute('role', 'slider');
  stop.setAttribute('aria-valuemin', 0);
  ruler.append(stop);
}
// the position of a stop from the edge of the window
const fromEdge = (side, x) => (side === 'left' ? x : ruler.clientWidth - x);
ruler.addEventListener('pointerdown', (event) => {
  const stop = event.target.closest('[data-margin]');
  if (stop && event.button === 0) {
    stop.setPointerCapture(event.pointerId);
    stop.focus();
    event.preventDefault();
  }
});
ruler.addEventListener('pointermove', (event) => {
  const stop = event.target.closest('[data-margin]');
  if (stop?.hasPointerCapture(event.pointerId)) {
    moveMargin(stop.dataset.margin, fromEdge(stop.dataset.margin, event.clientX));
  }
});
ruler.addEventListener('lostpointercapture', reportMargins);
ruler.addEventListener('keydown', (event) => {
  const side = event.target.dataset.margin;
  const step = { ArrowLeft: -kMarginStep, ArrowRight: kMarginStep }[event.key];
  if (side && step) {
    moveMargin(side, margins[side] + (side === 'left' ? step : -step));
    reportMargins();
    event.preventDefault();
  }
});
window.addEventListener('resize', applyMargins);
document.addEventListener('visibilitychange', applyMargins);
applyMargins();

/** Called by CDiaryView */
function setMargins(left, right) {
  margins.left = left;
  margins.right = right;
  applyMargins();
}

/** Called by CDiaryView */
function setFilter(text) {
  const filter = text.trim().toLowerCase();
  if (filter !== ui.filter) {
    ui.filter = filter;
    document.body.style.minHeight = '';
    draw();
    window.scrollTo(0, 0);
  }
}

/** Called by CDiaryView */
function setParts(...ids) {
  parts = new Set(ids);
  document.body.style.minHeight = '';
  draw();
}

/** Called by CDiaryView: opens or closes all items in the lists */
function setExpanded(on) {
  listed.forEach((key) => (on ? ui.opened.add(key) : ui.opened.delete(key)));
  draw();
}

/** Called by CDiaryView */
function setData(newData) {
  data = newData;
  data.screenIcons = data.icons;
  data.byKey = new Map([data.tracks, data.waypoints, data.routes, data.areas].flat().map((item) => [item.key, item]));
  for (const key of [...tiles.maps.keys()].filter((key) => !data.byKey.has(key))) {
    tiles.maps.delete(key);
  }
  ui.groups = new Set([...ui.groups].filter((group) => data.waypoints.some((wpt) => wpt.group === group)));
  const root = document.documentElement;
  root.lang = data.lang;
  document.title = data.name;
  root.style.colorScheme = data.dark ? 'dark' : 'light';
  root.classList.toggle('dark', data.dark);
  root.style.fontSize = `${data.fontSize}px`;
  for (const [name, color] of Object.entries(data.colors)) {
    root.style.setProperty(`--${name}`, color);
  }
  draw();
}
