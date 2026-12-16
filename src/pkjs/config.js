module.exports = [
  {
    type: 'heading',
    defaultValue: 'BarChart'
  },
  {
    type: 'text',
    defaultValue: 'Three vertical bars show hours, minutes, and seconds from left to right and span the full face height. The primary color fills the minutes bar. Hours use a darker tone of that color; seconds use a lighter tone. When digital time is on, the date sits at the top and each time unit is drawn on its own bar in a contrasting lighter or darker tone.'
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Colors'
      },
      {
        type: 'color',
        messageKey: 'BackgroundColor',
        defaultValue: '0x000000',
        label: 'Background',
        sunlight: true
      },
      {
        type: 'color',
        messageKey: 'HoursColor',
        defaultValue: '0x55AAFF',
        label: 'Primary color',
        sunlight: true
      },
      {
        type: 'toggle',
        messageKey: 'ShowDigitalTime',
        label: 'Show digital time',
        defaultValue: true
      },
      {
        type: 'color',
        messageKey: 'TimeColor',
        defaultValue: '0xFFFFFF',
        label: 'Digital time',
        sunlight: true
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Seconds'
      },
      {
        type: 'select',
        messageKey: 'SecondsInterval',
        defaultValue: '10',
        label: 'Update every',
        options: [
          { label: '1 second', value: '1' },
          { label: '10 seconds', value: '10' },
          { label: '30 seconds', value: '30' },
          { label: 'Balanced', value: 'adaptive' }
        ]
      },
      {
        type: 'text',
        defaultValue: 'Finer updates use more battery while the watch is awake. Balanced uses a 1-second sweep while the backlight is on, and for ten seconds after a wrist flick, then drops to every ten seconds. Sleep when idle also helps if you want a 1-second sweep while worn.'
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Battery'
      },
      {
        type: 'toggle',
        messageKey: 'BatterySave',
        label: 'Sleep when idle',
        defaultValue: false
      },
      {
        type: 'text',
        defaultValue: 'Stops all BarChart updates while charging, or after about five minutes with no motion. The screen goes black so a frozen time is not mistaken for the current time. Unplugging wakes the face. Shake or tap the watch to wake from idle sleep. Off-wrist is inferred from stillness, not a worn sensor.'
      }
    ]
  },
  {
    type: 'submit',
    defaultValue: 'Save'
  }
];
