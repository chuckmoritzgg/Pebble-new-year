var Clay = require('@rebble/clay');
var buildConfig = require('./config');
var sources = require('./sources');

var info = Pebble.getActiveWatchInfo && Pebble.getActiveWatchInfo();
var clay = new Clay(buildConfig(info ? info.platform : 'emery'));

Pebble.addEventListener('ready', function () {
  // Asks the watch which readings it shows. It answers with the same key.
  Pebble.sendAppMessage({ Readings: 0 });
});

Pebble.addEventListener('appmessage', function (e) {
  if (typeof e.payload.Readings === 'number') sources.watch(e.payload.Readings);
});
