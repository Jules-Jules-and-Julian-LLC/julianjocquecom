var gameController;
var touchStartX = 0;
var touchStartY = 0;
var swiping = false;
var minSwipeDistance = 30;

function setup() {
  frameRate(60);
  // Use full window on mobile, slight margin on desktop
  var isMobile = 'ontouchstart' in window || navigator.maxTouchPoints > 0;
  var margin = isMobile ? 10 : 50;
  createCanvas(windowWidth - margin, windowHeight - margin);
  colorMode(HSB, 360, 100, 100, 1);
  gameController = new GameController();

  // Setup swipe and D-pad button listeners
  setupSwipeControls();
  setupDpadControls();
}

function draw() {
  gameController.update();
  gameController.draw();
}

function keyPressed() {
  gameController.onKeyPressed(keyCode);
}

// Touch/swipe controls
// These listen to the browser's touch events directly. This version of p5 (0.5.6)
// throws inside its own touchend handler when the last finger lifts, so a p5
// touchEnded() function never gets called.
function setupSwipeControls() {
  window.addEventListener('touchstart', function(e) {
    swiping = true;
    touchStartX = e.changedTouches[0].clientX;
    touchStartY = e.changedTouches[0].clientY;
    e.preventDefault();
  }, { capture: true, passive: false });

  window.addEventListener('touchend', function(e) {
    // Keep the event away from p5's broken handler
    e.stopImmediatePropagation();
    if (swiping) {
      swipeEnded(e.changedTouches[0].clientX - touchStartX, e.changedTouches[0].clientY - touchStartY);
    }
  }, { capture: true, passive: false });
}

function swipeEnded(deltaX, deltaY) {
  // Only register as swipe if moved enough
  if (Math.abs(deltaX) < minSwipeDistance && Math.abs(deltaY) < minSwipeDistance) {
    return;
  }

  // Determine swipe direction based on which axis had more movement
  if (Math.abs(deltaX) > Math.abs(deltaY)) {
    // Horizontal swipe
    if (deltaX > 0) {
      gameController.onKeyPressed(RIGHT_ARROW);
    } else {
      gameController.onKeyPressed(LEFT_ARROW);
    }
  } else {
    // Vertical swipe
    if (deltaY > 0) {
      gameController.onKeyPressed(DOWN_ARROW);
    } else {
      gameController.onKeyPressed(UP_ARROW);
    }
  }
}

// D-pad button setup
function setupDpadControls() {
  var buttons = document.querySelectorAll('.dpad-btn');
  buttons.forEach(function(btn) {
    btn.addEventListener('touchstart', function(e) {
      e.preventDefault();
      // This touch is a button press, so it shouldn't also count as a swipe
      swiping = false;
      var dir = this.getAttribute('data-dir');
      handleDpadInput(dir);
    });
    btn.addEventListener('mousedown', function(e) {
      var dir = this.getAttribute('data-dir');
      handleDpadInput(dir);
    });
  });
}

function handleDpadInput(direction) {
  switch(direction) {
    case 'UP':
      gameController.onKeyPressed(UP_ARROW);
      break;
    case 'DOWN':
      gameController.onKeyPressed(DOWN_ARROW);
      break;
    case 'LEFT':
      gameController.onKeyPressed(LEFT_ARROW);
      break;
    case 'RIGHT':
      gameController.onKeyPressed(RIGHT_ARROW);
      break;
  }
}

// Handle window resize
function windowResized() {
  // Nothing gets redrawn once the game is over, so resizing then would blank the end screen
  if (!gameController.currentlyNotAFailure) {
    return;
  }
  var isMobile = 'ontouchstart' in window || navigator.maxTouchPoints > 0;
  var margin = isMobile ? 10 : 50;
  resizeCanvas(windowWidth - margin, windowHeight - margin);
  gameController.fruitManager.dropFruitOutsideArena();
}

// function keyReleased() {
//   var theresAKeyPressed = [LEFT_ARROW, RIGHT_ARROW, UP_ARROW, DOWN_ARROW].some(keyIsDown);
//   if(!theresAKeyPressed) {
//     snek.stahp();
//   }
// }