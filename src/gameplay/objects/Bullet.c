#include "Bullet.h"

void Bullet_Init(Bullet* bullet, float x, float y, float motionVecX, 
	float motionVecY, char color) {

	bullet->x = x;
	bullet->y = y;
	bullet->motionVecX = motionVecX;
	bullet->motionVecY = motionVecY;
	bullet->color = color;
	bullet->onScreen = 1;

	SDL_Rect animBallRect = {48 * bullet->color, 0, 48, 48};
	Animation_Init(&bullet->anim, TEX_GAME_OBJECTS, animBallRect);
    Animation_Set(&bullet->anim, 24, 47, 0);
}

void Bullet_Update(Bullet* bullet) {
	bullet->x += bullet->motionVecX * BULLET_SPEED;
	bullet->y += bullet->motionVecY * BULLET_SPEED;
}

void Bullet_Draw(Bullet* bullet) {
	Animation_Draw(&bullet->anim, bullet->x, bullet->y);
}

void BulletsArr_UpdateOnScreenStatus(BulletsArr* bulletsArr, int* chainBonus) {
	int w, h;
	SDL_GetWindowSize(engine.win, &w, &h);

	for (int i = 0; i < bulletsArr->len; i++)
		if (bulletsArr->bullets[i].x > w + 50 || 
		    bulletsArr->bullets[i].x < -50
		) {
			bulletsArr->bullets[i].onScreen = 0;
			*chainBonus = 0;
		} 
		
		else if (bulletsArr->bullets[i].y > h + 50 || 
				   bulletsArr->bullets[i].y < -50
		) {
			bulletsArr->bullets[i].onScreen = 0;
			*chainBonus = 0;
		}
}

void BulletsArr_AddBullet(BulletsArr* bulletsArr, Frog* frog) {
	for (int i = 0; i < bulletsArr->len; i++) {
		if (!bulletsArr->bullets[i].onScreen) {
			Bullet_Init(
				&bulletsArr->bullets[i], 
				frog->x + frog->forwardX*FROG_CUR_BALL_PAD, 
				frog->y + frog->forwardY*FROG_CUR_BALL_PAD,
				frog->forwardX,
				frog->forwardY,
				frog->color
			);
			Animation_SetAngle(&bulletsArr->bullets[i].anim, frog->rotation);
			
			return;
		}
	}

	Bullet_Init(
		&bulletsArr->bullets[bulletsArr->len], 
		frog->x + frog->forwardX*FROG_CUR_BALL_PAD, 
		frog->y + frog->forwardY*FROG_CUR_BALL_PAD,
		frog->forwardX,
		frog->forwardY,
		frog->color
	);
	Animation_SetAngle(&bulletsArr->bullets[bulletsArr->len].anim, frog->rotation);
	bulletsArr->len++;
}

static char Bullet_isInsertInBack(const Bullet* bullet, const Ball* ball, const Level* level) {
	float x1 = ball->x;
	float y1 = ball->y;
	float pos1 = ball->pos;

	float x2 = ball->x;
	float y2 = ball->y;
	float pos2 = ball->pos;

	if (pos1 < 0 || pos1 >= level->spiralLen) return 0;

	while (pos1 < level->spiralLen && pos1 - ball->pos < BALLS_CHAIN_PAD) {
		x1 += level->spiral[(int)pos1].dx * engine.scale_x * 0.5;
		y1 += level->spiral[(int)pos1].dy * engine.scale_y * 0.5;

		pos1 += 0.5 * 2;
	}

	while (ball->pos - pos2 < BALLS_CHAIN_PAD) {
		if (pos2 < 0) return 0;
		x2 -= level->spiral[(int)pos2].dx * engine.scale_x * 0.5;
		y2 -= level->spiral[(int)pos2].dy * engine.scale_y * 0.5;

		pos2 -= 0.5 * 2;
	}

	float distFront = (x1 - bullet->x) * (x1 - bullet->x);
	distFront += (y1 - bullet->y) * (y1 - bullet->y);

	float distBack = (x2 - bullet->x) * (x2 - bullet->x);
	distBack += (y2 - bullet->y) * (y2 - bullet->y);

	return distFront > distBack ? 1:0;
}

char Bullet_IsColliding(Bullet* bullet, Ball* ball) {
	float dist = (bullet->x - ball->x) * (bullet->x - ball->x);
	dist += (bullet->y - ball->y) * (bullet->y - ball->y);
	return dist < DISTANCE_TO_COLLIDE ? 1:0;
}

int Bullet_IsCollidingWithChain(Bullet* bullet, BallChain* ballChain) {
	for (int i = 0; i < ballChain->len; i++) {
		if (!ballChain->balls[i].isExploding && 
			!ballChain->balls[i].inTunnel &&
			Bullet_IsColliding(bullet, &ballChain->balls[i])
		) 
			return i;
	}
	return -1;
}

int Bullet_FindAutoAimTarget(const Frog* frog, BallChain* chain) {
	int target = -1;
	float nearestDistanceSquared = 0;
	bool targetIsGroup = false;
	const float collisionRadius = (float)sqrt(DISTANCE_TO_COLLIDE);

	for (int i = 0; i < chain->len; i++) {
		const Ball* ball = &chain->balls[i];
		if (ball->color != frog->color || ball->inTunnel || ball->isExploding)
			continue;

		float dx = ball->x - frog->x;
		float dy = ball->y - frog->y;
		float distanceSquared = dx * dx + dy * dy;
		if (distanceSquared <= FROG_CUR_BALL_PAD * FROG_CUR_BALL_PAD)
			continue;

		int start, end;
		BallChain_FindSubChain(chain, i, &start, &end);
		bool isGroup = start < end;
		if (targetIsGroup && !isGroup) continue;
		if (target >= 0 && isGroup == targetIsGroup && distanceSquared >= nearestDistanceSquared) continue;

		float distance = (float)sqrt(distanceSquared);
		float dirX = dx / distance;
		float dirY = dy / distance;
		// Test the path from the muzzle to the first contact with the target.
		float contact = distance - collisionRadius;
		if (contact < FROG_CUR_BALL_PAD) contact = FROG_CUR_BALL_PAD;
		bool blocked = false;
		for (int j = 0; j < chain->len; j++) {
			const Ball* other = &chain->balls[j];
			if ((j >= start && j <= end) || other->inTunnel || other->isExploding)
				continue;

			float otherX = other->x - frog->x;
			float otherY = other->y - frog->y;
			float along = otherX * dirX + otherY * dirY;
			if (along < FROG_CUR_BALL_PAD) along = FROG_CUR_BALL_PAD;
			if (along > contact) along = contact;
			float gapX = otherX - along * dirX;
			float gapY = otherY - along * dirY;
			if (gapX * gapX + gapY * gapY < DISTANCE_TO_COLLIDE) {
				blocked = true;
				break;
			}
		}
		if (!blocked) {
			target = i;
			nearestDistanceSquared = distanceSquared;
			targetIsGroup = isGroup;
		}
	}
	return target;
}

void BulletsArr_CollideWithChainUpdate(BulletsArr* bulletsArr, BallChain* ballChain, const Level* level) {
	for (int i = 0; i < bulletsArr->len; i++) {
		if (!bulletsArr->bullets[i].onScreen) continue;

		int collBall = Bullet_IsCollidingWithChain(&bulletsArr->bullets[i], ballChain);

		if (collBall != -1) {
			bulletsArr->bullets[i].onScreen = 0;
			
			char isInsertBack = Bullet_isInsertInBack(
				&bulletsArr->bullets[i], 
				&ballChain->balls[collBall], level);

			collBall = collBall + isInsertBack;

		    BallChain_Insert(ballChain, collBall, 
				bulletsArr->bullets[i].color, isInsertBack);
		}
	}
}

void BulletsArr_Update(BulletsArr* bulletsArr) {
	for (int i = 0; i < bulletsArr->len; i++) {
		if (bulletsArr->bullets[i].onScreen)
			Bullet_Update(&bulletsArr->bullets[i]);
	}
}

void BulletsArr_Draw(BulletsArr* bulletsArr) {
	for (int i = 0; i < bulletsArr->len; i++) {
		if (bulletsArr->bullets[i].onScreen)
			Bullet_Draw(&bulletsArr->bullets[i]);
	}
}