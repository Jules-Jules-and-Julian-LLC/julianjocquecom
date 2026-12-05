function FruitManager() {
	// Scale fruit size based on screen size for mobile
	var baseSize = Math.min(width, height);
	var scaledFruitSize = Math.max(15, Math.min(25, Math.floor(baseSize / 25)));
	return {
		fruitSize: scaledFruitSize,
		myDeliciousFruits: [],

		//Updates the fruit manager by checking if the snake's head has eaten any of its delicious fruit
		update: function(head) {
			var numCollisions = this.checkForCollision(head);
			if(this.myDeliciousFruits.length === 0) {
				this.addFruit();
			}

			return numCollisions;
		},

		draw: function() {
			this.myDeliciousFruits.forEach(function(point) {
				point.draw();
			});
		},

		checkForCollision: function(head) {
			var	currFruit,
				numCollisions = 0;
			for(var i = this.myDeliciousFruits.length - 1; i >= 0; i--) {
				currFruit = this.myDeliciousFruits[i];
				if(head.collides(currFruit)) {
					this.myDeliciousFruits.splice(i, 1);
					numCollisions++;
				}
			}

			return numCollisions;
		},

		// How far from the walls fruit has to stay. Smaller on smaller screens
		getMargin: function() {
			return Math.max(20, Math.min(50, Math.floor(Math.min(width, height) / 10)));
		},

		// For when the arena changes size. Fruit left outside it could never be got,
		// so it's removed and update() adds a new one
		dropFruitOutsideArena: function() {
			var margin = this.getMargin();
			this.myDeliciousFruits = this.myDeliciousFruits.filter(function(fruit) {
				return fruit.x >= margin && fruit.x <= width - margin &&
					fruit.y >= margin && fruit.y <= height - margin;
			});
		},

		addFruit: function() {
			var margin = this.getMargin();
			var randX = getRandomInt(margin, width - margin),
				randY = getRandomInt(margin, height - margin),
				fruitColor = color(0, 100, 100, 1);
			this.myDeliciousFruits.push(Point(randX, randY, this.fruitSize, this.fruitSize, fruitColor, true));
		}
	};
};
