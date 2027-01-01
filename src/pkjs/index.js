var Clay = require('@rebble/clay');
var buildConfig = require('./config');
var weather = require('./weather');

var watch = Pebble.getActiveWatchInfo && Pebble.getActiveWatchInfo();
var clay = new Clay(buildConfig(watch ? watch.platform : 'emery'));

Pebble.addEventListener('ready', function () {
  // Tells the watch that requests can be answered now.
  Pebble.sendAppMessage({ WeatherRequest: 1 });
});

Pebble.addEventListener('appmessage', function (e) {
  if (e.payload.WeatherRequest) {
    weather.update(function (report) { Pebble.sendAppMessage(report); });
  }
});
