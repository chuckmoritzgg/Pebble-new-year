// Builds the settings page. Values match src/c/settings.h and its defaults.
function complications(hasHeartRate) {
  var options = [
    { label: 'Empty', value: '0' },
    { label: 'Date', value: '1' },
    { label: 'Battery', value: '2' },
    { label: 'Steps', value: '3' },
    { label: 'Weather', value: '5' },
    { label: 'Week number', value: '6' },
    { label: 'Pebble complication 1', value: '7' },
    { label: 'Pebble complication 2', value: '8' },
    { label: 'Pebble complication 3', value: '9' },
    { label: 'Pebble complication 4', value: '10' },
    { label: 'Pebble complication 5', value: '11' }
  ];
  if (hasHeartRate) options.splice(4, 0, { label: 'Heart rate', value: '4' });
  return options;
}

module.exports = function (platform) {
  var round = platform === 'gabbro';
  var slots = round
    ? [['Top', '0'], ['Right', '3'], ['Bottom', '1'], ['Left', '2']]
    : [['Top left', '2'], ['Top right', '3'], ['Bottom left', '1'], ['Bottom right', '0']];

  return [
    { type: 'heading', defaultValue: 'Feuerwerk' },
    {
      type: 'section',
      items: [
        { type: 'heading', defaultValue: 'Look' },
        {
          type: 'select', messageKey: 'Dial', label: 'Time', defaultValue: round ? '0' : '1',
          options: [{ label: 'Hands', value: '0' }, { label: 'Digital', value: '1' }]
        },
        {
          type: 'select', messageKey: 'Theme', label: 'Theme', defaultValue: '0',
          options: [{ label: 'Dark', value: '0' }, { label: 'Light', value: '1' }]
        }
      ]
    },
    {
      type: 'section',
      items: [
        { type: 'heading', defaultValue: 'Fireworks and battery' },
        {
          type: 'select', messageKey: 'Interval', label: 'Fireworks', defaultValue: '20',
          options: [
            { label: 'Every 20 seconds', value: '20' },
            { label: 'Every minute', value: '60' },
            { label: 'Every 5 minutes', value: '300' },
            { label: 'Every 15 minutes', value: '900' },
            { label: 'Every 30 minutes', value: '1800' },
            { label: 'Every hour', value: '3600' },
            { label: 'Off', value: '0' }
          ]
        },
        {
          type: 'toggle', messageKey: 'Backlight', label: 'Backlight during fireworks',
          defaultValue: true,
          description: (round ? 'Lights up in white with each show. '
                              : 'Glows in the colours of the fireworks. ') +
            'Uses the most battery. Always off during Quiet Time and when the battery is low.'
        }
      ]
    },
    {
      type: 'section',
      items: [{ type: 'heading', defaultValue: 'Complications' }].concat(
        slots.map(function (slot, i) {
          return {
            type: 'select', messageKey: 'Slot' + i, label: slot[0], defaultValue: slot[1],
            options: complications(!round)
          };
        }),
        [
          {
            type: 'text',
            defaultValue: 'Pebble complications 1 to 5 are the readings you pick in the Pebble ' +
              'app under Settings, Plugins, Complications: your next event, the phone battery ' +
              'or anything a plugin offers. Weather also comes from the Pebble app, for your ' +
              'first weather location and in your units.'
          }
        ]
      )
    },
    { type: 'submit', defaultValue: 'Save' }
  ];
};
