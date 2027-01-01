// Readings from the Pebble app's plugins, sent to the watch as short texts.
// https://developer.repebble.com/guides/plugins/preview/
//
// Reading 0 is the weather at the user's first location. Readings 1 to 5 are
// the complications the user picked in the Pebble app, in their order.

// IconId in src/c/complications.h.
var ICON = {
  sun: 3, moon: 4, cloud: 5, rain: 6, snow: 7, calendar: 8, phone: 9, music: 10,
  bell: 11, chart: 12, home: 13, list: 14, star: 15
};
var CATEGORY_ICONS = {
  weather: ICON.cloud, calendar: ICON.calendar, phone: ICON.phone, music: ICON.music,
  notifications: ICON.bell, finance: ICON.chart, home: ICON.home, reminders: ICON.list,
  notes: ICON.list
};
var CONDITIONS = {
  sun: ['SUN', ICON.sun],
  partly_cloudy: ['FAIR', ICON.cloud],
  cloudy: ['CLOUD', ICON.cloud],
  light_rain: ['RAIN', ICON.rain],
  heavy_rain: ['RAIN', ICON.rain],
  light_snow: ['SNOW', ICON.snow],
  heavy_snow: ['SNOW', ICON.snow],
  rain_and_snow: ['SLEET', ICON.snow]
};
var WEATHER_EXTRAS = ['condition_code', 'sunrise', 'sunset'];
var NOTHING = '--';
var MAX_TEXT = 7;
// Unchanged readings are repeated this often, so the watch knows they are current.
var REPEAT_MS = 30 * 60 * 1000;

// Reduces a text to the characters the watchface's font has.
function clean(text) {
  return String(text).replace(/ß/g, 'ss').normalize('NFD').replace(/[\u0300-\u036f]/g, '')
    .toUpperCase().replace(/[\u2212\u2013\u2014]/g, '-').replace(/\u2019/g, "'")
    .replace(/°[CF]$/, '°')
    .replace(/[^A-Z0-9%.°\-:\/,+$€£&'()]+/g, ' ').trim();
}

function textOf(shape) {
  return shape && typeof shape.text === 'string' ? clean(shape.text) : '';
}

// A property offers the same reading in several shapes. Takes the best one.
function render(property) {
  if (!property) return { text: NOTHING };
  var text = textOf(property.shortText);
  if (text) return { text: text };
  if (property.numericValue) {
    var n = property.numericValue;
    return { text: clean(Math.round(n.value * 10) / 10 + (n.unit || '')) };
  }
  if (property.timestamp) return { time: Math.round(property.timestamp.value) };
  if (property.boolean) return { text: property.boolean.value ? 'ON' : 'OFF' };
  return { text: textOf(property.longText) || NOTHING };
}

function conditionOf(properties) {
  var code = properties.condition_code || {};
  return CONDITIONS[((code.shortText || code.longText || {}).text)];
}

function weatherIcon(properties, nowSeconds) {
  var condition = conditionOf(properties);
  var icon = condition ? condition[1] : ICON.cloud;
  var rise = properties.sunrise && properties.sunrise.timestamp;
  var set = properties.sunset && properties.sunset.timestamp;
  if (icon === ICON.sun && rise && set && (nowSeconds < rise.value || nowSeconds >= set.value)) {
    return ICON.moon;
  }
  return icon;
}

// Turns an update from a source into { icon, text } or { icon, time }.
function reading(category, property, instance, nowSeconds) {
  var properties = (instance && instance.properties) || {};
  var result = render(properties[property]);
  result.icon = CATEGORY_ICONS[category] || ICON.star;
  if (category === 'weather') {
    result.icon = weatherIcon(properties, nowSeconds);
    var condition = conditionOf(properties);
    if (condition && (property === 'condition' || property === 'condition_code')) {
      result.text = condition[0];
    }
  }
  if (result.text) result.text = result.text.slice(0, MAX_TEXT).trim();
  return result;
}

// Sends one message at a time: the watch takes no second one before the first is done.
var queue = [], sending = false;

function pump() {
  if (sending || !queue.length) return;
  var item = queue.shift();
  sending = true;
  var finish = function () { sending = false; pump(); };
  Pebble.sendAppMessage(item.message, finish, function () {
    if (item.retries-- > 0) queue.push(item);
    setTimeout(finish, 1000);
  });
}

var sent = {};  // per reading: what the watch has, and since when

function send(id, result) {
  var message = {
    ReadingId: id, ReadingIcon: result.icon, ReadingText: result.text || '',
    ReadingTime: result.time || 0
  };
  var key = JSON.stringify(message);
  if (sent[id] && sent[id].key === key && Date.now() - sent[id].at < REPEAT_MS) return;
  sent[id] = { key: key, at: Date.now() };
  // A newer value replaces one that is still waiting.
  queue = queue.filter(function (item) { return item.message.ReadingId !== id; });
  queue.push({ message: message, retries: 2 });
  pump();
}

var subscriptions = {};  // per reading, plus 'picks' for the user's list

function drop(id) {
  if (subscriptions[id]) subscriptions[id].subscription.unsubscribe();
  delete subscriptions[id];
}

function follow(id, category, item, index, property) {
  var signature = [category, item, index, property].join('/');
  if (subscriptions[id] && subscriptions[id].signature === signature) return;
  drop(id);
  delete sent[id];
  subscriptions[id] = {
    signature: signature,
    subscription: Pebble.subscribeToSource({
      category: category,
      item: item,
      properties: [property].concat(category === 'weather' ? WEATHER_EXTRAS : []),
      limit: index + 1,
      onData: function (update) {
        send(id, reading(category, property, (update.instances || [])[index], Date.now() / 1000));
      },
      // For example a permission the user has not given. Later updates may still come.
      onError: function (error) {
        console.log(category + '/' + item + ': ' + (error && (error.code + ' ' + error.message)));
      }
    })
  };
}

function followPicks(wanted) {
  subscriptions.picks = {
    subscription: Pebble.subscribeToSource({
      category: 'preferences',
      item: 'complications',
      onData: function (update) {
        var picks = update.instances || [];
        wanted.forEach(function (id) {
          var p = picks[id - 1] && picks[id - 1].properties;
          if (p && p.category && p.item && p.property) {
            follow(id, p.category.shortText.text, p.item.shortText.text,
              p.index ? Math.round(p.index.numericValue.value) : 0, p.property.shortText.text);
          } else {  // the user picked fewer than this
            drop(id);
            send(id, { icon: ICON.star, text: '' });
          }
        });
      },
      onError: function (error) { console.log('complications: ' + (error && error.code)); }
    })
  };
}

// Starts afresh with the readings in the bit mask.
function watch(mask) {
  Object.keys(subscriptions).forEach(drop);
  sent = {};
  if (!mask) return;
  if (!Pebble.subscribeToSource) {
    console.log('Plugins need version 2.0 or later of the Pebble app');
    return;
  }
  if (mask & 1) follow(0, 'weather', 'location', 0, 'temperature');
  var wanted = [1, 2, 3, 4, 5].filter(function (id) { return mask & (1 << id); });
  if (wanted.length) followPicks(wanted);
}

module.exports = { watch: watch, reading: reading };
