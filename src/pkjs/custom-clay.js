module.exports = function() {
  var clayConfig = this;

  function syncDigitalTimeColor() {
    var color = clayConfig.getItemByMessageKey('TimeColor');
    if (!color) {
      return;
    }
    if (this.get()) {
      color.show();
    } else {
      color.hide();
    }
  }

  clayConfig.on(clayConfig.EVENTS.AFTER_BUILD, function() {
    var toggle = clayConfig.getItemByMessageKey('ShowDigitalTime');
    if (!toggle) {
      return;
    }
    syncDigitalTimeColor.call(toggle);
    toggle.on('change', syncDigitalTimeColor);
  });
};
