var R = require('./MiyooRenderer');
module.exports = function (game) { var s = game.scale.baseSize; game.canvas = document.createElement('canvas'); game.canvas.width = s.width; game.canvas.height = s.height; game.renderer = new R(game); };
