// Current weather from Open-Meteo, which needs no account or key.
// Icon numbers are IconId in src/c/complications.h.
var SUN = 3, MOON = 4, CLOUD = 5, RAIN = 6, SNOW = 7, STORM = 8;

function iconFor(code, isDay) {  // WMO weather codes
  if (code <= 1) return isDay ? SUN : MOON;
  if (code <= 48) return CLOUD;
  if ((code >= 71 && code <= 77) || code === 85 || code === 86) return SNOW;
  if (code >= 95) return STORM;
  return RAIN;
}

function parse(text) {
  var now = JSON.parse(text).current;
  if (typeof now.temperature_2m !== 'number') throw new Error('no temperature');
  return {
    WeatherTemp: Math.round(now.temperature_2m * 10),
    WeatherIcon: iconFor(now.weather_code, now.is_day)
  };
}

function fetch(position, done) {
  // Two decimals are about a kilometre: enough for weather.
  var url = 'https://api.open-meteo.com/v1/forecast' +
    '?latitude=' + position.coords.latitude.toFixed(2) +
    '&longitude=' + position.coords.longitude.toFixed(2) +
    '&current=temperature_2m,weather_code,is_day';
  var request = new XMLHttpRequest();
  request.onload = function () {
    try {
      done(parse(request.responseText));
    } catch (e) {
      console.log('Weather: unexpected answer, status ' + request.status);
    }
  };
  request.onerror = function () { console.log('Weather: request failed'); };
  request.open('GET', url);
  request.send();
}

module.exports = {
  parse: parse,
  update: function (done) {
    navigator.geolocation.getCurrentPosition(
      function (position) { fetch(position, done); },
      function (error) {
        console.log('Weather: no location' + (error ? ', ' + error.message : ''));
      },
      { timeout: 15000, maximumAge: 30 * 60 * 1000 });
  }
};
