/* RevMatch HUD standalone offline service worker.
   Scope = the directory this file is served from (site root or any subfolder), so the
   same files work whether the app is hosted at the site root or under a subpath. */
'use strict';
var CACHE = 'revmatch-v19';
var SCOPE = new URL('./', self.location.href).pathname;
function at(name) { return SCOPE + name; }
var PRECACHE = [
  SCOPE, at('index.html'), at('manifest.webmanifest'),
  at('icon.svg'), at('icon-512.png'), at('apple-touch-icon.png'),
  at('fonts/d-din-bold.woff2'),
  at('orbitron.woff'), at('rajdhani-b.woff'), at('rajdhani-sb.woff'),
  at('revmatch.js'), at('revmatch.wasm')
];

// Fetch one asset and store it under `key`. `<scope>index.html` may be served by the host as a
// redirect to `<scope>`, and a redirected response cannot be used for navigations,
// so the page itself is fetched from `<scope>` and stored under both keys.
function precacheOne(cache, key) {
  var src = key === at('index.html') ? SCOPE : key;
  return fetch(new Request(src, { cache: 'reload', credentials: 'same-origin' })).then(function (res) {
    if (!res || res.status !== 200 || res.redirected) throw new Error('HTTP ' + (res && res.status) + ' ' + src);
    return cache.put(key, res);
  });
}

self.addEventListener('install', function (event) {
  event.waitUntil(caches.open(CACHE).then(function (cache) {
    return Promise.all(PRECACHE.map(function (u) { return precacheOne(cache, u); }));
  }).then(function () { return self.skipWaiting(); }));
});

self.addEventListener('activate', function (event) {
  event.waitUntil(caches.keys().then(function (keys) {
    return Promise.all(keys.filter(function (k) {
      return k.indexOf('revmatch-') === 0 && k !== CACHE;
    }).map(function (k) { return caches.delete(k); }));
  }).then(function () { return self.clients.claim(); }));
});

function isPage(pathname) {
  return pathname === SCOPE.slice(0, -1) || pathname === SCOPE || pathname === at('index.html');
}

function cachedPage(cache) {
  return cache.match(SCOPE).then(function (hit) {
    return hit || cache.match(at('index.html'));
  }).then(function (hit) {
    return hit || new Response('Offline', { status: 503, headers: { 'Content-Type': 'text/plain' } });
  });
}

// Network-first for the page; fall back to the cached page when offline.
function networkFirstPage(request) {
  return caches.open(CACHE).then(function (cache) {
    return fetch(request).then(function (res) {
      if (res && res.status === 200 && res.type === 'basic' && !res.redirected) {
        cache.put(SCOPE, res.clone());
        cache.put(at('index.html'), res.clone());
      }
      if (res && res.status >= 500) return cachedPage(cache).then(function (hit) { return hit || res; });
      return res;
    }).catch(function () {
      return cachedPage(cache);
    });
  });
}

// Cache-first for fonts / icons / manifest, with network fallback and cache update.
function cacheFirst(request) {
  return caches.open(CACHE).then(function (cache) {
    return cache.match(request, { ignoreSearch: true }).then(function (hit) {
      var refresh = fetch(request).then(function (res) {
        if (res && res.status === 200 && res.type === 'basic' && !res.redirected) cache.put(request, res.clone());
        return res;
      });
      if (hit) { refresh.catch(function () {}); return hit; }
      return refresh;
    });
  });
}

self.addEventListener('fetch', function (event) {
  var request = event.request;
  if (request.method !== 'GET') return;
  var url;
  try { url = new URL(request.url); } catch (e) { return; }
  if (url.origin !== self.location.origin) return;
  var path = url.pathname;
  if (path.indexOf(SCOPE) !== 0 && path !== SCOPE.slice(0, -1)) return;
  if (request.mode === 'navigate' || isPage(path)) {
    event.respondWith(networkFirstPage(request));
    return;
  }
  event.respondWith(cacheFirst(request));
});
